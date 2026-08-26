namespace LiNbO3;

public readonly record struct SineFitResult(double Amplitude, double Offset, double RootMeanSquareError);

public static class SineAmplitudeEstimator
{
    public static SineFitResult Estimate(IReadOnlyList<double> samples, double sampleRate, double frequency)
    {
        ArgumentNullException.ThrowIfNull(samples);
        if (samples.Count < 8)
            throw new ArgumentException("At least eight samples are required for sine fitting.", nameof(samples));
        if (!double.IsFinite(sampleRate) || sampleRate <= 0)
            throw new ArgumentOutOfRangeException(nameof(sampleRate));
        if (!double.IsFinite(frequency) || frequency <= 0 || frequency >= sampleRate / 2.0)
            throw new ArgumentOutOfRangeException(nameof(frequency));

        double omega = 2.0 * Math.PI * frequency / sampleRate;
        double sumY = 0, sumS = 0, sumC = 0;
        double sumSS = 0, sumCC = 0, sumSC = 0, sumYS = 0, sumYC = 0;

        for (int index = 0; index < samples.Count; index++)
        {
            double y = samples[index];
            double sine = Math.Sin(omega * index);
            double cosine = Math.Cos(omega * index);
            sumY += y;
            sumS += sine;
            sumC += cosine;
            sumSS += sine * sine;
            sumCC += cosine * cosine;
            sumSC += sine * cosine;
            sumYS += y * sine;
            sumYC += y * cosine;
        }

        double count = samples.Count;
        double centeredSS = sumSS - sumS * sumS / count;
        double centeredCC = sumCC - sumC * sumC / count;
        double centeredSC = sumSC - sumS * sumC / count;
        double centeredYS = sumYS - sumY * sumS / count;
        double centeredYC = sumYC - sumY * sumC / count;
        double determinant = centeredSS * centeredCC - centeredSC * centeredSC;
        if (Math.Abs(determinant) < 1e-12)
            throw new InvalidOperationException("The captured samples cannot be fitted to the requested sine frequency.");

        double sineCoefficient = (centeredYS * centeredCC - centeredYC * centeredSC) / determinant;
        double cosineCoefficient = (centeredYC * centeredSS - centeredYS * centeredSC) / determinant;
        double offset = (sumY - sineCoefficient * sumS - cosineCoefficient * sumC) / count;
        double squaredError = 0;
        for (int index = 0; index < samples.Count; index++)
        {
            double fitted = offset + sineCoefficient * Math.Sin(omega * index) +
                            cosineCoefficient * Math.Cos(omega * index);
            double error = samples[index] - fitted;
            squaredError += error * error;
        }

        return new SineFitResult(
            Math.Sqrt(sineCoefficient * sineCoefficient + cosineCoefficient * cosineCoefficient),
            offset,
            Math.Sqrt(squaredError / count));
    }
}
