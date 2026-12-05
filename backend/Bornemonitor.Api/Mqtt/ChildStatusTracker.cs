namespace Bornemonitor.Api.Mqtt;

public record StatusChange(string State, DateTime? LastSeen);

public class ChildStatusTracker(TimeSpan timeout, DateTime startedAt)
{
    private readonly Lock gate = new Lock();

    private DateTime? lastReceivedAt;
    private DateTime? lastSeen;
    private string? publishedState;

    public void Restore(string? state, DateTime? lastSeenBefore)
    {
        lock (gate)
        {
            publishedState ??= state;
            lastSeen ??= lastSeenBefore;
        }
    }

    public void RecordTelemetry(DateTime timestamp, DateTime now)
    {
        lock (gate)
        {
            lastReceivedAt = now;
            lastSeen = timestamp;
        }
    }

    public StatusChange? Check(DateTime now)
    {
        lock (gate)
        {
            DateTime lastActivity = lastReceivedAt ?? startedAt;
            bool isOnline = now - lastActivity < timeout && lastReceivedAt != null;
            bool isOffline = now - lastActivity >= timeout;

            if (isOnline && publishedState != "online")
            {
                publishedState = "online";
                return new StatusChange("online", null);
            }

            if (isOffline && publishedState != "offline")
            {
                publishedState = "offline";
                return new StatusChange("offline", lastSeen);
            }

            return null;
        }
    }

    public void PublishFailed()
    {
        lock (gate)
        {
            publishedState = null;
        }
    }
}
