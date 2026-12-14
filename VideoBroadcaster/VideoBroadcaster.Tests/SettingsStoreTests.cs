using VideoBroadcaster.Core;
using Xunit;

namespace VideoBroadcaster.Tests;

public class SettingsStoreTests : IDisposable
{
    private readonly string _dir;

    public SettingsStoreTests()
    {
        _dir = Path.Combine(Path.GetTempPath(), "VideoBroadcaster.Tests", Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(_dir);
    }

    public void Dispose()
    {
        if (Directory.Exists(_dir))
        {
            Directory.Delete(_dir, recursive: true);
        }
    }

    private string SettingsPath => Path.Combine(_dir, "nested", "settings.json");

    [Fact]
    public void Load_MissingFileReturnsDefaults()
    {
        BroadcasterSettings settings = SettingsStore.Load(SettingsPath);

        Assert.Equal("192.168.3.6:3265", settings.Address);
        Assert.Equal(600, settings.BoundsX);
        Assert.Equal(320, settings.BoundsWidth);
        Assert.Equal(255, settings.Brightness);
        Assert.True(settings.FpsLimitEnabled);
        Assert.Equal("30", settings.FpsLimitText);
        Assert.True(settings.PreviewEnabled);
        Assert.False(settings.FlipHorizontally);
    }

    [Fact]
    public void SaveLoad_Roundtrip()
    {
        BroadcasterSettings expected = new()
        {
            Address = "10.0.0.5:3265",
            BoundsX = 12,
            BoundsY = 34,
            BoundsWidth = 640,
            BoundsHeight = 480,
            Brightness = 128,
            FlipHorizontally = true,
            FpsLimitEnabled = false,
            FpsLimitText = "60",
            PreviewEnabled = false,
            PreviewShowResult = true,
        };

        SettingsStore.Save(SettingsPath, expected);
        BroadcasterSettings actual = SettingsStore.Load(SettingsPath);

        Assert.Equal(expected.Address, actual.Address);
        Assert.Equal(expected.BoundsX, actual.BoundsX);
        Assert.Equal(expected.BoundsY, actual.BoundsY);
        Assert.Equal(expected.BoundsWidth, actual.BoundsWidth);
        Assert.Equal(expected.BoundsHeight, actual.BoundsHeight);
        Assert.Equal(expected.Brightness, actual.Brightness);
        Assert.Equal(expected.FlipHorizontally, actual.FlipHorizontally);
        Assert.Equal(expected.FpsLimitEnabled, actual.FpsLimitEnabled);
        Assert.Equal(expected.FpsLimitText, actual.FpsLimitText);
        Assert.Equal(expected.PreviewEnabled, actual.PreviewEnabled);
        Assert.Equal(expected.PreviewShowResult, actual.PreviewShowResult);
    }

    [Fact]
    public void Save_CreatesDirectoryAndLeavesNoTempFile()
    {
        SettingsStore.Save(SettingsPath, new BroadcasterSettings());

        Assert.True(File.Exists(SettingsPath));
        Assert.False(File.Exists(SettingsPath + ".tmp"));
    }

    [Fact]
    public void Load_CorruptJsonReturnsDefaults()
    {
        Directory.CreateDirectory(Path.GetDirectoryName(SettingsPath)!);
        File.WriteAllText(SettingsPath, "{ это не json");

        BroadcasterSettings settings = SettingsStore.Load(SettingsPath);

        Assert.Equal(255, settings.Brightness);
        Assert.Equal("192.168.3.6:3265", settings.Address);
    }

    [Fact]
    public void Load_InvalidFieldsAreSanitized()
    {
        Directory.CreateDirectory(Path.GetDirectoryName(SettingsPath)!);
        File.WriteAllText(SettingsPath,
            """{"address":" ","boundsWidth":0,"boundsHeight":-5,"brightness":9999,"fpsLimitText":""}""");

        BroadcasterSettings settings = SettingsStore.Load(SettingsPath);

        Assert.Equal("192.168.3.6:3265", settings.Address);
        Assert.Equal(320, settings.BoundsWidth);
        Assert.Equal(280, settings.BoundsHeight);
        Assert.Equal(255, settings.Brightness);
        Assert.Equal("30", settings.FpsLimitText);
    }
}
