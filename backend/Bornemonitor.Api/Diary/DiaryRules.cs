using Bornemonitor.Api.Data;
using Bornemonitor.Api.Mqtt;

namespace Bornemonitor.Api.Diary;

public enum DiaryDecision
{
    Create,
    Close,
    IgnoreDuplicate,
    StopWithoutStart,
    Invalid
}

public static class DiaryRules
{
    private static readonly string[] DurationTypes = ["sleep", "walk"];
    private static readonly string[] InstantTypes = ["eat", "diaper"];

    public static DiaryDecision Decide(DiaryEventMessage msg, bool isDuration, DiaryEntry? existing)
    {
        if (!isDuration)
        {
            if (!InstantTypes.Contains(msg.Type) || msg.Action != null)
                return DiaryDecision.Invalid;
            return existing == null ? DiaryDecision.Create : DiaryDecision.IgnoreDuplicate;
        }

        if (!DurationTypes.Contains(msg.Type))
            return DiaryDecision.Invalid;

        if (msg.Action == "start")
            return existing == null ? DiaryDecision.Create : DiaryDecision.IgnoreDuplicate;

        if (msg.Action == "stop")
        {
            if (existing == null)
                return DiaryDecision.StopWithoutStart;
            if (existing.Type != msg.Type)
                return DiaryDecision.Invalid;
            return existing.EndedAt == null ? DiaryDecision.Close : DiaryDecision.IgnoreDuplicate;
        }

        return DiaryDecision.Invalid;
    }
}
