using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using VideoBroadcaster.Core;

namespace VideoBroadcaster;

/// <summary>
/// Захват области экрана и даунскейл до видеокадра 16x28.
/// Буферы переиспользуются между кадрами и не аллоцируются в цикле;
/// возвращаемый спан живёт до следующего вызова <see cref="Capture"/>.
/// </summary>
internal sealed class ScreenCapture : IDisposable
{
    private readonly Bitmap _result = new(FrameConverter.FrameWidth, FrameConverter.FrameHeight);
    private readonly Graphics _grResult;
    private readonly ImageAttributes _wrapMode = new();
    private readonly byte[] _bgra = new byte[FrameConverter.FrameWidth * FrameConverter.FrameHeight * 4];
    private Bitmap? _source;
    private Graphics? _grSource;
    private Size _sourceSize;

    public ScreenCapture()
    {
        _grResult = Graphics.FromImage(_result);
        _grResult.CompositingMode = CompositingMode.SourceCopy;
        _grResult.CompositingQuality = CompositingQuality.HighQuality;
        _grResult.InterpolationMode = InterpolationMode.HighQualityBicubic;
        _grResult.SmoothingMode = SmoothingMode.HighQuality;
        _grResult.PixelOffsetMode = PixelOffsetMode.HighQuality;
        _wrapMode.SetWrapMode(WrapMode.TileFlipXY);
    }

    /// <summary>Шаг строки результата в байтах (Format32bppArgb после LockBits).</summary>
    public int StrideBytes { get; private set; }

    /// <summary>Исходный снимок области экрана (для превью в форме).</summary>
    public Bitmap SourceBitmap => _source ?? throw new InvalidOperationException("Capture ещё не вызывался.");

    /// <summary>Даунскейл до 16x28 (для превью в форме).</summary>
    public Bitmap ResultBitmap => _result;

    /// <summary>Общий TileFlipXY для отрисовок формы, как было раньше.</summary>
    public ImageAttributes WrapAttributes => _wrapMode;

    /// <summary>
    /// Захватывает область, даунскейлит и сразу конвертирует в кадр прошивки.
    /// Синхронный метод: спан пикселей не обязан жить через await вызывающего цикла.
    /// </summary>
    public void CaptureInto(Rectangle bounds, Span<byte> frameBytes, bool flipHorizontally, int brightness, int maxBrightness)
    {
        ReadOnlySpan<byte> bgra = Capture(bounds);
        FrameConverter.Convert(
            bgra,
            FrameConverter.FrameWidth,
            FrameConverter.FrameHeight,
            StrideBytes,
            frameBytes,
            flipHorizontally,
            brightness,
            maxBrightness);
    }

    private ReadOnlySpan<byte> Capture(Rectangle bounds)
    {
        EnsureSource(bounds.Size);
        Bitmap source = _source!;

        _grSource!.CopyFromScreen(bounds.Location, Point.Empty, bounds.Size);
        // Высота назначения +3 — прежнее поведение даунскейла, сохранено как есть;
        // визуально проверить на елке при случае (PR1, этап ядра).
        _grResult.DrawImage(
            source,
            new Rectangle(0, 0, FrameConverter.FrameWidth, FrameConverter.FrameHeight + 3),
            0, 0, source.Width, source.Height,
            GraphicsUnit.Pixel, _wrapMode);

        BitmapData data = _result.LockBits(
            new Rectangle(Point.Empty, _result.Size),
            ImageLockMode.ReadOnly,
            PixelFormat.Format32bppArgb);
        try
        {
            StrideBytes = data.Stride;
            if (data.Stride == _bgra.Length / FrameConverter.FrameHeight)
            {
                Marshal.Copy(data.Scan0, _bgra, 0, _bgra.Length);
            }
            else
            {
                int rowBytes = FrameConverter.FrameWidth * 4;
                for (int y = 0; y < FrameConverter.FrameHeight; y++)
                {
                    Marshal.Copy(data.Scan0 + y * data.Stride,
                                 _bgra, y * rowBytes,
                                 rowBytes);
                }
            }
        }
        finally
        {
            _result.UnlockBits(data);
        }

        return _bgra;
    }

    private void EnsureSource(Size size)
    {
        if (_source is not null && _sourceSize == size)
        {
            return;
        }

        _grSource?.Dispose();
        _source?.Dispose();
        _source = new Bitmap(size.Width, size.Height);
        _sourceSize = size;
        _grSource = Graphics.FromImage(_source);
        _grSource.CompositingMode = CompositingMode.SourceCopy;
        _grSource.CompositingQuality = CompositingQuality.HighSpeed;
        _grSource.InterpolationMode = InterpolationMode.Low;
        _grSource.SmoothingMode = SmoothingMode.HighSpeed;
        _grSource.PixelOffsetMode = PixelOffsetMode.HighSpeed;
    }

    public void Dispose()
    {
        _grSource?.Dispose();
        _source?.Dispose();
        _grResult.Dispose();
        _result.Dispose();
        _wrapMode.Dispose();
    }
}
