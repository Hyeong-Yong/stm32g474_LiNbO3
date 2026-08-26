using System.Globalization;
using System.Text;
using System.Threading.Channels;

namespace LiNbO3;

public sealed class DataRecorder : IAsyncDisposable
{
    private Channel<AdcDataBlock>? _blocks;
    private StreamWriter? _writer;
    private Task? _writerTask;
    private long _writtenSamples;
    private long _droppedBlocks;

    public bool IsRecording => _writerTask is not null;
    public long WrittenSamples => Interlocked.Read(ref _writtenSamples);
    public long DroppedBlocks => Interlocked.Read(ref _droppedBlocks);

    public void Start(string path, DeviceInfo? deviceInfo)
    {
        if (IsRecording)
            throw new InvalidOperationException("A recording is already active.");
        string? directory = Path.GetDirectoryName(path);
        if (!string.IsNullOrEmpty(directory))
            Directory.CreateDirectory(directory);
        _blocks = Channel.CreateBounded<AdcDataBlock>(new BoundedChannelOptions(256)
        {
            SingleReader = true,
            SingleWriter = true,
            FullMode = BoundedChannelFullMode.Wait
        });
        _writer = new StreamWriter(path, false, new UTF8Encoding(false), 1024 * 1024);
        _writer.WriteLine($"# created_utc={DateTime.UtcNow:O}");
        if (deviceInfo is not null)
        {
            _writer.WriteLine($"# device={deviceInfo.Name}");
            _writer.WriteLine($"# firmware={deviceInfo.FirmwareVersion}");
            _writer.WriteLine($"# sample_rate_hz={deviceInfo.SampleRate}");
            _writer.WriteLine($"# adc_bits={deviceInfo.AdcBits}");
        }
        _writer.WriteLine("sample_index,time_seconds,raw,voltage_v,packet_sequence,device_dropped_blocks");
        Interlocked.Exchange(ref _writtenSamples, 0);
        Interlocked.Exchange(ref _droppedBlocks, 0);
        _writerTask = Task.Run(WriterLoop);
    }

    public void TryWrite(AdcDataBlock block)
    {
        if (IsRecording && _blocks is not null && !_blocks.Writer.TryWrite(block))
            Interlocked.Increment(ref _droppedBlocks);
    }

    private async Task WriterLoop()
    {
        if (_writer is null || _blocks is null)
            return;
        await foreach (AdcDataBlock block in _blocks.Reader.ReadAllAsync())
        {
            var text = new StringBuilder(block.Samples.Length * 64);
            double fullScale = (1u << block.AdcBits) - 1u;
            for (int i = 0; i < block.Samples.Length; i++)
            {
                ulong index = block.SampleIndex + (ulong)i;
                double time = index / (double)block.SampleRate;
                double voltage = block.Samples[i] * 3.3 / fullScale;
                text.Append(index).Append(',')
                    .Append(time.ToString("G17", CultureInfo.InvariantCulture)).Append(',')
                    .Append(block.Samples[i]).Append(',')
                    .Append(voltage.ToString("G17", CultureInfo.InvariantCulture)).Append(',')
                    .Append(block.Sequence).Append(',')
                    .Append(block.DeviceDroppedBlocks).AppendLine();
            }
            await _writer.WriteAsync(text.ToString());
            Interlocked.Add(ref _writtenSamples, block.Samples.Length);
        }
        await _writer.FlushAsync();
    }

    public async Task StopAsync()
    {
        if (_writerTask is null || _blocks is null)
            return;
        _blocks.Writer.TryComplete();
        await _writerTask;
        await _writer!.DisposeAsync();
        _writer = null;
        _writerTask = null;
        _blocks = null;
    }

    public async ValueTask DisposeAsync()
    {
        if (IsRecording)
            await StopAsync();
    }
}
