using System.Buffers;
using System.IO.Ports;

namespace LiNbO3;

public sealed class SerialConnection : IDisposable
{
    private readonly SerialPort _port;
    private readonly PacketParser _parser;
    private readonly object _writeLock = new();
    private CancellationTokenSource? _cts;
    private Task? _readTask;

    public bool IsOpen => _port.IsOpen;
    public string PortName => _port.PortName;

    public event Action<Packet>? PacketReceived;
    public event Action<string>? Log;
    public event Action<Exception>? Error;

    public SerialConnection(PacketParser parser, string portName, int baudRate = 115200)
    {
        _parser = parser;
        _port = new SerialPort(portName, baudRate, Parity.None, 8, StopBits.One)
        {
            Handshake = Handshake.None,
            ReadBufferSize = 1024 * 1024,
            WriteBufferSize = 64 * 1024,
            ReadTimeout = 20,
            WriteTimeout = 500,
            DtrEnable = true,
            RtsEnable = true
        };
    }

    public void Connect()
    {
        if (_port.IsOpen)
            return;
        _parser.Reset();
        _port.Open();
        _port.DiscardInBuffer();
        _port.DiscardOutBuffer();
        _cts = new CancellationTokenSource();
        _readTask = Task.Run(() => ReadLoop(_cts.Token));
        Log?.Invoke($"Connected to {_port.PortName} at 115200 8-N-1");
    }

    public void Send(byte instruction, ReadOnlySpan<byte> payload)
    {
        byte[] packet = PacketEncoder.Encode(instruction, payload);
        lock (_writeLock)
        {
            if (!_port.IsOpen)
                throw new InvalidOperationException("Serial port is not connected.");
            _port.Write(packet, 0, packet.Length);
        }
        Log?.Invoke($"TX {Instructions.NameOf(instruction)} ({packet.Length} bytes)");
    }

    public void Disconnect()
    {
        _cts?.Cancel();
        try
        {
            if (_port.IsOpen)
                _port.Close();
            _readTask?.Wait(500);
        }
        catch (AggregateException)
        {
        }
        finally
        {
            _readTask = null;
            _cts?.Dispose();
            _cts = null;
        }
        Log?.Invoke("Disconnected");
    }

    private void ReadLoop(CancellationToken cancellationToken)
    {
        byte[] buffer = ArrayPool<byte>.Shared.Rent(64 * 1024);
        try
        {
            while (!cancellationToken.IsCancellationRequested)
            {
                try
                {
                    int available = _port.BytesToRead;
                    if (available <= 0)
                    {
                        _parser.CheckTimeout();
                        Thread.Sleep(1);
                        continue;
                    }
                    int count = _port.Read(buffer, 0, Math.Min(available, buffer.Length));
                    if (count > 0)
                        _parser.Parse(buffer.AsSpan(0, count), packet => PacketReceived?.Invoke(packet));
                }
                catch (TimeoutException)
                {
                    _parser.CheckTimeout();
                }
                catch (Exception) when (cancellationToken.IsCancellationRequested || !_port.IsOpen)
                {
                    break;
                }
                catch (Exception ex)
                {
                    Error?.Invoke(ex);
                    Thread.Sleep(10);
                }
            }
        }
        finally
        {
            ArrayPool<byte>.Shared.Return(buffer);
        }
    }

    public void Dispose()
    {
        Disconnect();
        _port.Dispose();
    }
}
