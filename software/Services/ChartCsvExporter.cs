using System.Globalization;
using System.Text;

namespace LiNbO3;

public static class ChartCsvExporter
{
    public static async Task SaveAsync(string filePath, IReadOnlyList<double> samples,
                                       uint sampleRate, CancellationToken cancellationToken = default)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(filePath);
        ArgumentNullException.ThrowIfNull(samples);
        ArgumentOutOfRangeException.ThrowIfZero(sampleRate);

        await using var writer = new StreamWriter(
            filePath, false, new UTF8Encoding(encoderShouldEmitUTF8Identifier: false), 65_536);
        await writer.WriteLineAsync("SampleIndex,TimeSeconds,VoltageVolts");

        double samplePeriod = 1.0 / sampleRate;
        for (int index = 0; index < samples.Count; index++)
        {
            cancellationToken.ThrowIfCancellationRequested();
            string time = (index * samplePeriod).ToString("G17", CultureInfo.InvariantCulture);
            string voltage = samples[index].ToString("G17", CultureInfo.InvariantCulture);
            await writer.WriteLineAsync($"{index},{time},{voltage}");
        }
    }
}
