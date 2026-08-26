namespace LiNbO3;

public sealed record SweepResult(
    double AppliedAmplitudeVolts,
    double MeasuredAmplitudeVolts,
    double MeasuredOffsetVolts,
    double RootMeanSquareErrorVolts,
    int SampleCount,
    double FrequencyHz,
    ushort Cycles);
