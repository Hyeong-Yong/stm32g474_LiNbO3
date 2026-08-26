using System.Buffers.Binary;
using System.Text;

namespace LiNbO3;

internal static class DeviceProtocol
{
    public static byte[] CreateDacPayload(byte channel, int millivolts)
    {
        byte[] payload = new byte[5];
        payload[0] = channel;
        BinaryPrimitives.WriteInt32LittleEndian(payload.AsSpan(1), millivolts);
        return payload;
    }

    public static byte[] CreateWaveformPayload(byte channel, uint frequencyMillihz,
                                               int amplitudeMillivolts, int offsetMillivolts)
    {
        byte[] payload = new byte[13];
        payload[0] = channel;
        BinaryPrimitives.WriteUInt32LittleEndian(payload.AsSpan(1, 4), frequencyMillihz);
        BinaryPrimitives.WriteInt32LittleEndian(payload.AsSpan(5, 4), amplitudeMillivolts);
        BinaryPrimitives.WriteInt32LittleEndian(payload.AsSpan(9, 4), offsetMillivolts);
        return payload;
    }

    public static byte[] CreateSweepCapturePayload(byte channel, uint frequencyMillihz,
                                                   int amplitudeMillivolts, ushort cycles)
    {
        byte[] payload = new byte[11];
        payload[0] = channel;
        BinaryPrimitives.WriteUInt32LittleEndian(payload.AsSpan(1, 4), frequencyMillihz);
        BinaryPrimitives.WriteInt32LittleEndian(payload.AsSpan(5, 4), amplitudeMillivolts);
        BinaryPrimitives.WriteUInt16LittleEndian(payload.AsSpan(9, 2), cycles);
        return payload;
    }

    public static bool TryDecodeAdc(Packet packet, out AdcDataBlock? block)
    {
        block = null;
        ReadOnlySpan<byte> data = packet.Data;
        if (packet.Instruction != Instructions.AdcData || data.Length < 24)
            return false;
        ushort count = BinaryPrimitives.ReadUInt16LittleEndian(data.Slice(16, 2));
        if (data.Length != 24 + count * 2)
            return false;
        ushort[] samples = new ushort[count];
        for (int i = 0; i < samples.Length; i++)
            samples[i] = BinaryPrimitives.ReadUInt16LittleEndian(data.Slice(24 + i * 2, 2));
        block = new AdcDataBlock(
            BinaryPrimitives.ReadUInt32LittleEndian(data.Slice(0, 4)),
            BinaryPrimitives.ReadUInt64LittleEndian(data.Slice(4, 8)),
            BinaryPrimitives.ReadUInt32LittleEndian(data.Slice(12, 4)),
            data[18], data[19],
            BinaryPrimitives.ReadUInt32LittleEndian(data.Slice(20, 4)), samples);
        return true;
    }

    public static bool TryDecodeDeviceInfo(Packet packet, out DeviceInfo? info)
    {
        info = null;
        ReadOnlySpan<byte> data = packet.Data;
        if (packet.Instruction != Instructions.DeviceInfoReply || data.Length < 36)
            return false;
        int zero = data.Slice(20, 16).IndexOf((byte)0);
        ReadOnlySpan<byte> name = zero >= 0 ? data.Slice(20, zero) : data.Slice(20, 16);
        info = new DeviceInfo(
            data[0], $"{data[1]}.{data[2]}.{data[3]}",
            BinaryPrimitives.ReadUInt32LittleEndian(data.Slice(4, 4)),
            BinaryPrimitives.ReadUInt16LittleEndian(data.Slice(8, 2)), data[10], data[11],
            BinaryPrimitives.ReadInt32LittleEndian(data.Slice(12, 4)),
            BinaryPrimitives.ReadInt32LittleEndian(data.Slice(16, 4)),
            Encoding.ASCII.GetString(name),
            data.Length >= 40 ? BinaryPrimitives.ReadUInt16LittleEndian(data.Slice(36, 2)) : (ushort)0,
            data.Length >= 40 ? BinaryPrimitives.ReadUInt16LittleEndian(data.Slice(38, 2)) : (ushort)0);
        return true;
    }

    public static bool TryDecodeDacStatus(Packet packet, out DacStatus? status)
    {
        status = null;
        if (packet.Instruction != Instructions.DacStatus || packet.Data.Length != 9)
            return false;
        status = new DacStatus(packet.Data[0],
            BinaryPrimitives.ReadInt32LittleEndian(packet.Data.AsSpan(1, 4)),
            BinaryPrimitives.ReadInt32LittleEndian(packet.Data.AsSpan(5, 4)));
        return true;
    }

    public static bool TryDecodeWaveformStatus(Packet packet, out WaveformStatus? status)
    {
        status = null;
        if (packet.Instruction != Instructions.WaveformStatus || packet.Data.Length != 16)
            return false;
        status = new WaveformStatus(packet.Data[0], packet.Data[1] != 0, packet.Data[2], packet.Data[3],
            BinaryPrimitives.ReadUInt32LittleEndian(packet.Data.AsSpan(4, 4)),
            BinaryPrimitives.ReadInt32LittleEndian(packet.Data.AsSpan(8, 4)),
            BinaryPrimitives.ReadInt32LittleEndian(packet.Data.AsSpan(12, 4)));
        return true;
    }

    public static bool TryDecodeSweepStatus(Packet packet, out SweepCaptureStatus? status)
    {
        status = null;
        if (packet.Instruction != Instructions.SweepStatus || packet.Data.Length != 24)
            return false;
        status = new SweepCaptureStatus(
            packet.Data[0], (SweepCaptureState)packet.Data[1], packet.Data[2], packet.Data[3],
            BinaryPrimitives.ReadUInt32LittleEndian(packet.Data.AsSpan(4, 4)),
            BinaryPrimitives.ReadInt32LittleEndian(packet.Data.AsSpan(8, 4)),
            BinaryPrimitives.ReadUInt32LittleEndian(packet.Data.AsSpan(12, 4)),
            BinaryPrimitives.ReadUInt32LittleEndian(packet.Data.AsSpan(16, 4)),
            BinaryPrimitives.ReadUInt32LittleEndian(packet.Data.AsSpan(20, 4)));
        return true;
    }
}
