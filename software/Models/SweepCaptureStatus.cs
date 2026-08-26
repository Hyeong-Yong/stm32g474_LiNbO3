namespace LiNbO3;

public enum SweepCaptureState : byte
{
    Idle = 0,
    Capturing = 1,
    Complete = 2,
    Cancelled = 3,
    Error = 4
}

public sealed record SweepCaptureStatus(
    byte Status,
    SweepCaptureState State,
    byte Channel,
    byte Cycles,
    uint FrequencyMillihz,
    int AppliedAmplitudeMillivolts,
    uint TargetSamples,
    uint CapturedSamples,
    uint DroppedBlocks);
