using MQTTnet;
using MQTTnet.Protocol;
using System.Collections.Concurrent;
using System.Text.Json;
using System.Text.Json.Serialization;
using Bornemonitor.Api.Data;
using Bornemonitor.Api.Diary;
using Microsoft.EntityFrameworkCore;

namespace Bornemonitor.Api.Mqtt;

public class MqttService(IConfiguration config, ILogger<MqttService> logger, IDbContextFactory<AppDbContext> dbFactory) : BackgroundService
{
    private const string TopicFilter = "child/#";
    private const string StatusTopic = "child/status";

    private static readonly TimeSpan SaveInterval = TimeSpan.FromMinutes(15);

    private static readonly TimeSpan OfflineTimeout = TimeSpan.FromSeconds(60);
    private static readonly TimeSpan CheckInterval = TimeSpan.FromSeconds(5);

    private static readonly TimeSpan ReconnectDelay = TimeSpan.FromSeconds(5);

    private static readonly JsonSerializerOptions JsonOptions = new JsonSerializerOptions()
    {
        PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower,
        DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull
    };

    private readonly ConcurrentQueue<Measurement> measurementQueue = new ConcurrentQueue<Measurement>();

    private readonly ConcurrentQueue<(DiaryEventMessage Message, bool IsDuration)> diaryQueue = new ConcurrentQueue<(DiaryEventMessage Message, bool IsDuration)>();

    private readonly ChildStatusTracker statusTracker = new ChildStatusTracker(OfflineTimeout, DateTime.UtcNow);

    protected override async Task ExecuteAsync(CancellationToken stoppingToken)
    {
        IMqttClient client = new MqttClientFactory().CreateMqttClient();

        client.ApplicationMessageReceivedAsync += eventArgs =>
        {
            string topic = eventArgs.ApplicationMessage.Topic;
            string? payload = eventArgs.ApplicationMessage.ConvertPayloadToString();

            try
            {
                if (topic == "child/telemetry")
                    HandleTelemetry(payload);
                else if (topic == "child/event/duration")
                    QueueDiaryEvent(payload, isDuration: true);
                else if (topic == "child/event/instant")
                    QueueDiaryEvent(payload, isDuration: false);
                else if (topic == StatusTopic && eventArgs.ApplicationMessage.Retain)
                    RestoreStatus(payload);
            }
            catch (Exception ex)
            {
                logger.LogError(ex, "Failed to handle {Topic}: {Payload}", topic, payload);
            }

            return Task.CompletedTask;
        };

        MqttClientOptions options = new MqttClientOptionsBuilder()
            .WithTcpServer(config["Mqtt:Host"], 8883)
            .WithCredentials(config["Mqtt:Username"], config["Mqtt:Password"])
            .WithTlsOptions(tls => tls.UseTls())
            .WithClientId($"backend-{Guid.NewGuid():N}")
            .Build();

        statusTracker.Restore(null, await GetLastMeasurementTimeAsync(stoppingToken));

        client.DisconnectedAsync += async eventArgs =>
        {
            if (stoppingToken.IsCancellationRequested || !eventArgs.ClientWasConnected)
                return;

            logger.LogWarning("Lost connection to MQTT broker: {Reason}", eventArgs.Reason);
            await ReconnectAsync(client, options, stoppingToken);
        };

        await ConnectAndSubscribeAsync(client, options, stoppingToken);

        using PeriodicTimer timer = new PeriodicTimer(CheckInterval);
        DateTime lastSave = DateTime.UtcNow;
        try
        {
            while (await timer.WaitForNextTickAsync(stoppingToken))
            {
                await PublishStatusIfChangedAsync(client, stoppingToken);
                await SaveDiaryEventsAsync();

                if (DateTime.UtcNow - lastSave >= SaveInterval)
                {
                    await SaveMeasurementsAsync();
                    lastSave = DateTime.UtcNow;
                }
            }
        }
        catch (OperationCanceledException)
        {
        }

        try
        {
            await client.DisconnectAsync();
        }
        catch (Exception ex)
        {
            logger.LogWarning(ex, "Failed to disconnect from MQTT broker");
        }

        await SaveDiaryEventsAsync();
        await SaveMeasurementsAsync();
    }

    private async Task ConnectAndSubscribeAsync(IMqttClient client, MqttClientOptions options, CancellationToken stoppingToken)
    {
        await client.ConnectAsync(options, stoppingToken);
        logger.LogInformation("Connected to MQTT broker {Host} as {ClientId}", config["Mqtt:Host"], options.ClientId);

        await client.SubscribeAsync(TopicFilter, MqttQualityOfServiceLevel.AtLeastOnce, stoppingToken);
        logger.LogInformation("Subscribed to {Topic}", TopicFilter);
    }

    private async Task ReconnectAsync(IMqttClient client, MqttClientOptions options, CancellationToken stoppingToken)
    {
        while (!stoppingToken.IsCancellationRequested)
        {
            try
            {
                await Task.Delay(ReconnectDelay, stoppingToken);
                await ConnectAndSubscribeAsync(client, options, stoppingToken);
                return;
            }
            catch (OperationCanceledException)
            {
                return;
            }
            catch (Exception ex)
            {
                logger.LogError(ex, "Reconnect to MQTT broker failed, trying again in {Delay}", ReconnectDelay);
            }
        }
    }

    private void HandleTelemetry(string? payload)
    {
        TelemetryMessage msg = JsonSerializer.Deserialize<TelemetryMessage>(payload ?? "", JsonOptions)!;

        measurementQueue.Enqueue(new Measurement
        {
            TemperatureC = msg.TemperatureC,
            HumidityPct = msg.HumidityPct,
            LightLevel = msg.LightLevel,
            Timestamp = msg.Timestamp
        });

        statusTracker.RecordTelemetry(msg.Timestamp, DateTime.UtcNow);
    }

    private void QueueDiaryEvent(string? payload, bool isDuration)
    {
        DiaryEventMessage msg = JsonSerializer.Deserialize<DiaryEventMessage>(payload ?? "", JsonOptions)!;
        diaryQueue.Enqueue((msg, isDuration));
    }

    private async Task SaveDiaryEventsAsync()
    {
        if (diaryQueue.IsEmpty)
            return;

        using AppDbContext db = dbFactory.CreateDbContext();

        while (diaryQueue.TryPeek(out (DiaryEventMessage Message, bool IsDuration) item))
        {
            DiaryEventMessage msg = item.Message;
            try
            {
                DiaryEntry? existing = await db.DiaryEntries.FirstOrDefaultAsync(e => e.EventId == msg.EventId);
                DiaryDecision decision = DiaryRules.Decide(msg, item.IsDuration, existing);

                if (decision == DiaryDecision.Create)
                    db.DiaryEntries.Add(new DiaryEntry { EventId = msg.EventId, Type = msg.Type, StartedAt = msg.Timestamp });
                else if (decision == DiaryDecision.Close)
                    existing!.EndedAt = msg.Timestamp;

                await db.SaveChangesAsync();
                diaryQueue.TryDequeue(out _);
                logger.LogInformation("Diary {Type} {Action} {EventId}: {Decision}", msg.Type, msg.Action ?? "instant", msg.EventId, decision);
            }
            catch (DbUpdateException ex) when (ex.InnerException is Npgsql.PostgresException { SqlState: Npgsql.PostgresErrorCodes.UniqueViolation })
            {
                diaryQueue.TryDequeue(out _);
                logger.LogWarning("Diary event {EventId} already saved, skipped", msg.EventId);
                return;
            }
            catch (Exception ex)
            {
                logger.LogError(ex, "Failed to save diary event {EventId}, will retry", msg.EventId);
                return;
            }
        }
    }

    private void RestoreStatus(string? payload)
    {
        ChildStatusMessage msg = JsonSerializer.Deserialize<ChildStatusMessage>(payload ?? "", JsonOptions)!;
        statusTracker.Restore(msg.State, msg.LastSeen);
        logger.LogInformation("Last published child status: {State}", msg.State);
    }

    private async Task PublishStatusIfChangedAsync(IMqttClient client, CancellationToken stoppingToken)
    {
        if (!client.IsConnected)
            return;

        StatusChange? change = statusTracker.Check(DateTime.UtcNow);
        if (change == null)
            return;

        ChildStatusMessage msg = new ChildStatusMessage { State = change.State, LastSeen = change.LastSeen };
        MqttApplicationMessage message = new MqttApplicationMessageBuilder()
            .WithTopic(StatusTopic)
            .WithPayload(JsonSerializer.Serialize(msg, JsonOptions))
            .WithQualityOfServiceLevel(MqttQualityOfServiceLevel.AtLeastOnce)
            .WithRetainFlag()
            .Build();

        try
        {
            await client.PublishAsync(message, stoppingToken);
            logger.LogInformation("Published child status {State}, last seen {LastSeen}", change.State, change.LastSeen);
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            statusTracker.PublishFailed();
            logger.LogError(ex, "Failed to publish child status {State}, will retry", change.State);
            return;
        }

        try
        {
            using AppDbContext db = dbFactory.CreateDbContext();
            db.ChildStatusChanges.Add(new ChildStatusChange { State = change.State, Timestamp = DateTime.UtcNow });
            await db.SaveChangesAsync(stoppingToken);
        }
        catch (Exception ex)
        {
            logger.LogError(ex, "Failed to save child status {State}", change.State);
        }
    }

    private async Task<DateTime?> GetLastMeasurementTimeAsync(CancellationToken stoppingToken)
    {
        try
        {
            using AppDbContext db = dbFactory.CreateDbContext();
            return await db.Measurements.MaxAsync(m => (DateTime?)m.Timestamp, stoppingToken);
        }
        catch (Exception ex)
        {
            logger.LogError(ex, "Failed to read the last measurement time");
            return null;
        }
    }

    private async Task SaveMeasurementsAsync()
    {
        List<Measurement> batch = new List<Measurement>();
        while (measurementQueue.TryDequeue(out Measurement? measurement))
            batch.Add(measurement);

        if (batch.Count == 0)
            return;

        try
        {
            using AppDbContext db = dbFactory.CreateDbContext();
            db.Measurements.AddRange(batch);
            await db.SaveChangesAsync();
            logger.LogInformation("Saved {Count} measurements", batch.Count);
        }
        catch (Exception ex)
        {
            foreach (Measurement measurement in batch)
                measurementQueue.Enqueue(measurement);
            logger.LogError(ex, "Failed to save {Count} measurements, will retry", batch.Count);
        }
    }
}
