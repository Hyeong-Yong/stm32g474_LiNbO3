namespace LiNbO3;

public readonly record struct Packet(byte Instruction, byte[] Data, ushort Crc);
