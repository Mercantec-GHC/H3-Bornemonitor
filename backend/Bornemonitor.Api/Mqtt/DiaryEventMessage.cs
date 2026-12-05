namespace Bornemonitor.Api.Mqtt;

public class DiaryEventMessage
{
    public required long EventId { get; set; }
    public required string Type { get; set; }
    public string? Action { get; set; }
    public required DateTime Timestamp { get; set; }
}
