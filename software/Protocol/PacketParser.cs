using System.Diagnostics;

namespace LiNbO3;

public sealed class PacketParser
{
    private enum State { Stx, LengthLow, LengthHigh, Instruction, Data, CrcLow, CrcHigh, Etx }

    private readonly byte[] _crcData = new byte[ProtocolConstants.MaxPayloadLength + 4];
    private readonly byte[] _payload = new byte[ProtocolConstants.MaxPayloadLength];
    private readonly Stopwatch _clock = Stopwatch.StartNew();
    private State _state;
    private int _length;
    private int _payloadLength;
    private int _payloadPosition;
    private int _crcDataLength;
    private byte _instruction;
    private ushort _receivedCrc;
    private long _lastByteMs;

    public long ValidPacketCount { get; private set; }
    public long CrcErrorCount { get; private set; }
    public long FormatErrorCount { get; private set; }

    public PacketParser() => Reset();

    public void Reset()
    {
        _state = State.Stx;
        _length = 0;
        _payloadLength = 0;
        _payloadPosition = 0;
        _crcDataLength = 0;
        _instruction = 0;
        _receivedCrc = 0;
        _lastByteMs = _clock.ElapsedMilliseconds;
    }

    public void Parse(ReadOnlySpan<byte> bytes, Action<Packet> onPacket)
    {
        foreach (byte value in bytes)
        {
            long now = _clock.ElapsedMilliseconds;
            if (_state != State.Stx && now - _lastByteMs > ProtocolConstants.TimeoutMs)
            {
                FormatErrorCount++;
                Reset();
            }
            _lastByteMs = now;

            switch (_state)
            {
                case State.Stx:
                    if (value == ProtocolConstants.Stx)
                    {
                        _crcData[0] = value;
                        _crcDataLength = 1;
                        _state = State.LengthLow;
                    }
                    break;
                case State.LengthLow:
                    _length = value;
                    _crcData[_crcDataLength++] = value;
                    _state = State.LengthHigh;
                    break;
                case State.LengthHigh:
                    _length |= value << 8;
                    _crcData[_crcDataLength++] = value;
                    _payloadLength = _length - 3;
                    if (_length < 3 || _payloadLength > ProtocolConstants.MaxPayloadLength)
                    {
                        FormatErrorCount++;
                        Reset();
                    }
                    else
                    {
                        _state = State.Instruction;
                    }
                    break;
                case State.Instruction:
                    _instruction = value;
                    _crcData[_crcDataLength++] = value;
                    _state = _payloadLength == 0 ? State.CrcLow : State.Data;
                    break;
                case State.Data:
                    _payload[_payloadPosition++] = value;
                    _crcData[_crcDataLength++] = value;
                    if (_payloadPosition == _payloadLength)
                        _state = State.CrcLow;
                    break;
                case State.CrcLow:
                    _receivedCrc = value;
                    _state = State.CrcHigh;
                    break;
                case State.CrcHigh:
                    _receivedCrc |= (ushort)(value << 8);
                    _state = State.Etx;
                    break;
                case State.Etx:
                    if (value != ProtocolConstants.Etx)
                        FormatErrorCount++;
                    else if (Crc16.Compute(_crcData.AsSpan(0, _crcDataLength)) != _receivedCrc)
                        CrcErrorCount++;
                    else
                    {
                        ValidPacketCount++;
                        onPacket(new Packet(_instruction, _payload.AsSpan(0, _payloadLength).ToArray(), _receivedCrc));
                    }
                    Reset();
                    break;
            }
        }
    }

    public void CheckTimeout()
    {
        if (_state != State.Stx && _clock.ElapsedMilliseconds - _lastByteMs > ProtocolConstants.TimeoutMs)
        {
            FormatErrorCount++;
            Reset();
        }
    }
}
