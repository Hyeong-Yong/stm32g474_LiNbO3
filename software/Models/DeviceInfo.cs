namespace LiNbO3;

public sealed record DeviceInfo(
    byte ProtocolVersion,
    string FirmwareVersion,
    uint SampleRate,
    ushort BlockSamples,
    byte AdcBits,
    byte ChannelCount,
    int DacMinimumMillivolts,
    int DacMaximumMillivolts,
    string Name,
    ushort WaveformPoints,
    ushort WaveformMaximumFrequencyHz);
