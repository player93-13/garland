using System.Text.Json;

namespace VideoBroadcaster.Core;

/// <summary>
/// JSON-хранилище настроек: один файл, атомарная замена при записи
/// (запись во временный файл + замена), битый или отсутствующий файл
/// при загрузке означает дефолты, а не падение.
/// </summary>
public static class SettingsStore
{
    private static readonly JsonSerializerOptions Options = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
        PropertyNameCaseInsensitive = true,
        WriteIndented = true,
    };

    public static BroadcasterSettings Load(string path)
    {
        ArgumentNullException.ThrowIfNull(path);

        try
        {
            if (!File.Exists(path))
            {
                return new BroadcasterSettings();
            }

            string json = File.ReadAllText(path);
            BroadcasterSettings? settings = JsonSerializer.Deserialize<BroadcasterSettings>(json, Options);
            return settings?.Sanitize() ?? new BroadcasterSettings();
        }
        catch (Exception ex) when (ex is IOException or JsonException or UnauthorizedAccessException)
        {
            return new BroadcasterSettings();
        }
    }

    public static void Save(string path, BroadcasterSettings settings)
    {
        ArgumentNullException.ThrowIfNull(path);
        ArgumentNullException.ThrowIfNull(settings);

        string? directory = Path.GetDirectoryName(Path.GetFullPath(path));
        if (!string.IsNullOrEmpty(directory))
        {
            Directory.CreateDirectory(directory);
        }

        string json = JsonSerializer.Serialize(settings.Sanitize(), Options);
        string tempPath = path + ".tmp";
        File.WriteAllText(tempPath, json);
        File.Move(tempPath, path, overwrite: true);
    }
}
