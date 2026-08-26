namespace LiNbO3;

public sealed record DacStatus(byte Status, int ChannelAMillivolts, int ChannelBMillivolts);
