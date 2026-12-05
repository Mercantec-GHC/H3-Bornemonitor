namespace Bornemonitor.Api.Data;

public class ChildStatusChange
{
    public long Id { get; set; }
    public string State { get; set; } = "";
    public DateTime Timestamp { get; set; }
}
