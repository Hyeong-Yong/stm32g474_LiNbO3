namespace LiNbO3;

public sealed record AdcDataBlock(
    uint Sequence,
    ulong SampleIndex,
    uint SampleRate,
    byte AdcBits,
    byte Channel,
    uint DeviceDroppedBlocks,
    ushort[] Samples);
