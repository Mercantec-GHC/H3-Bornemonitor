namespace Bornemonitor.Api.Mqtt;

public class ChildStatusMessage
{
    public required string State { get; set; }
    public DateTime? LastSeen { get; set; }
}
