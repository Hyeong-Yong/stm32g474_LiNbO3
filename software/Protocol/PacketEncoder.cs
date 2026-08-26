using System.Buffers.Binary;

namespace LiNbO3;

internal static class PacketEncoder
{
    public static byte[] Encode(byte instruction, ReadOnlySpan<byte> payload)
    {
        int length = payload.Length + 3;
        byte[] packet = new byte[payload.Length + 7];
        packet[0] = ProtocolConstants.Stx;
        BinaryPrimitives.WriteUInt16LittleEndian(packet.AsSpan(1, 2), checked((ushort)length));
        packet[3] = instruction;
        payload.CopyTo(packet.AsSpan(4));
        ushort crc = Crc16.Compute(packet.AsSpan(0, payload.Length + 4));
        BinaryPrimitives.WriteUInt16LittleEndian(packet.AsSpan(payload.Length + 4, 2), crc);
        packet[^1] = ProtocolConstants.Etx;
        return packet;
    }
}
