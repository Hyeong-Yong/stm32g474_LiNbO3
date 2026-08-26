using System.Text.Json;

namespace LiNbO3;

internal sealed record ApplicationSettings(string? PortName);

internal static class ApplicationSettingsStore
{
    private static readonly string SettingsPath = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "LiNbO3", "settings.json");

    public static ApplicationSettings Load()
    {
        try
        {
            return File.Exists(SettingsPath)
                ? JsonSerializer.Deserialize<ApplicationSettings>(File.ReadAllText(SettingsPath)) ?? new(null)
                : new(null);
        }
        catch
        {
            return new(null);
        }
    }

    public static void Save(ApplicationSettings settings)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(SettingsPath)!);
        File.WriteAllText(SettingsPath, JsonSerializer.Serialize(settings,
            new JsonSerializerOptions { WriteIndented = true }));
    }
}
