namespace LiNbO3;

internal static class ProtocolConstants
{
    public const byte Stx = 0x02;
    public const byte Etx = 0x03;
    public const int TimeoutMs = 250;
    public const int MaxPayloadLength = 4096;
}

internal static class Instructions
{
    public const byte AdcAcquire = 0x01;
    public const byte StreamStart = 0x02;
    public const byte StreamStop = 0x03;
    public const byte DacSet = 0x10;
    public const byte DacGet = 0x11;
    public const byte WaveformStart = 0x12;
    public const byte WaveformStop = 0x13;
    public const byte SweepCaptureStart = 0x14;
    public const byte SweepCaptureStop = 0x15;
    public const byte DeviceInfo = 0x20;

    public const byte AdcData = 0x81;
    public const byte DacStatus = 0x90;
    public const byte WaveformStatus = 0x91;
    public const byte SweepStatus = 0x92;
    public const byte DeviceInfoReply = 0xA0;
    public const byte Ack = 0xF0;
    public const byte Error = 0xFF;

    public static string NameOf(byte instruction) => instruction switch
    {
        AdcAcquire => "ADC_ACQUIRE",
        StreamStart => "STREAM_START",
        StreamStop => "STREAM_STOP",
        DacSet => "DAC_SET",
        DacGet => "DAC_GET",
        WaveformStart => "WAVEFORM_START",
        WaveformStop => "WAVEFORM_STOP",
        SweepCaptureStart => "SWEEP_CAPTURE_START",
        SweepCaptureStop => "SWEEP_CAPTURE_STOP",
        DeviceInfo => "DEVICE_INFO",
        AdcData => "ADC_DATA",
        DacStatus => "DAC_STATUS",
        WaveformStatus => "WAVEFORM_STATUS",
        SweepStatus => "SWEEP_STATUS",
        DeviceInfoReply => "DEVICE_INFO_REPLY",
        Ack => "ACK",
        Error => "ERROR",
        _ => $"0x{instruction:X2}"
    };
}
