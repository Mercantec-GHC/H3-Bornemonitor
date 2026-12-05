namespace Bornemonitor.Api.Data;

public class DiaryEntry
{
    public long Id { get; set; }
    public long EventId { get; set; }
    public string Type { get; set; } = "";
    public DateTime StartedAt { get; set; }
    public DateTime? EndedAt { get; set; }
}
