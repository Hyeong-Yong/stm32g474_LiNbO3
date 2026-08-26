using System.Globalization;
using System.Text;

namespace LiNbO3;

public static class SweepCsvExporter
{
    public static async Task SaveAsync(string filePath, IReadOnlyList<SweepResult> results)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(filePath);
        ArgumentNullException.ThrowIfNull(results);

        await using var writer = new StreamWriter(
            filePath, false, new UTF8Encoding(encoderShouldEmitUTF8Identifier: false), 65_536);
        await writer.WriteLineAsync(
            "AppliedAmplitudeVolts,MeasuredAmplitudeVolts,MeasuredOffsetVolts,RmseVolts,SampleCount,FrequencyHz,Cycles");
        foreach (SweepResult result in results)
        {
            await writer.WriteLineAsync(string.Join(',',
                Format(result.AppliedAmplitudeVolts),
                Format(result.MeasuredAmplitudeVolts),
                Format(result.MeasuredOffsetVolts),
                Format(result.RootMeanSquareErrorVolts),
                result.SampleCount.ToString(CultureInfo.InvariantCulture),
                Format(result.FrequencyHz),
                result.Cycles.ToString(CultureInfo.InvariantCulture)));
        }
    }

    private static string Format(double value) => value.ToString("G17", CultureInfo.InvariantCulture);
}
