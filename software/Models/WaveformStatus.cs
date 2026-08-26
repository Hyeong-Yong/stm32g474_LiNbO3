namespace LiNbO3;

public sealed record WaveformStatus(
    byte Status,
    bool Running,
    byte Channel,
    byte PointCount,
    uint FrequencyMillihz,
    int AmplitudeMillivolts,
    int OffsetMillivolts);
