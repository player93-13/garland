namespace VideoBroadcaster.Core;

/// <summary>
/// Настройки транслятора, сохраняемые между запусками.
/// Дефолты совпадают с прежними жёстко зашитыми в форму значениями.
/// </summary>
public sealed class BroadcasterSettings
{
    public string Address { get; set; } = "192.168.3.6:3265";

    public int BoundsX { get; set; } = 600;

    public int BoundsY { get; set; }

    public int BoundsWidth { get; set; } = 320;

    public int BoundsHeight { get; set; } = 280;

    public int Brightness { get; set; } = 255;

    public bool FlipHorizontally { get; set; }

    public bool FpsLimitEnabled { get; set; } = true;

    public string FpsLimitText { get; set; } = "30";

    public bool PreviewEnabled { get; set; } = true;

    public bool PreviewShowResult { get; set; }

    /// <summary>
    /// Приводит поля из файла к допустимым значениям на месте:
    /// пустой адрес и нулевой размер области заменяются дефолтами,
    /// яркость ограничивается шкалой слайдера UI (0..255).
    /// </summary>
    public BroadcasterSettings Sanitize()
    {
        BroadcasterSettings defaults = new();

        if (string.IsNullOrWhiteSpace(Address))
        {
            Address = defaults.Address;
        }

        if (BoundsWidth <= 0)
        {
            BoundsWidth = defaults.BoundsWidth;
        }

        if (BoundsHeight <= 0)
        {
            BoundsHeight = defaults.BoundsHeight;
        }

        Brightness = Math.Clamp(Brightness, 0, 255);

        if (string.IsNullOrWhiteSpace(FpsLimitText))
        {
            FpsLimitText = defaults.FpsLimitText;
        }

        return this;
    }
}
