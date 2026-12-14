namespace VideoBroadcaster.Core;

/// <summary>
/// Конвертер кадра в формат прошивки espAll.
///
/// Контракт кадра (прошивка принимает UDP-пакет целиком в буфер
/// <c>wallBytes</c> и трактует его как <c>Color matrix[16][28]</c>):
/// ширина 16, высота 28, три байта на пиксель в порядке R, G, B,
/// порядок пикселей — по колонкам: сначала все строки x=0 сверху вниз,
/// затем x=1 и т.д. (column-major).
/// </summary>
public static class FrameConverter
{
    /// <summary>Ширина видеокадра, пикселей (прошивка: VIDEO_WIDTH).</summary>
    public const int FrameWidth = 16;

    /// <summary>Высота видеокадра, пикселей (прошивка: VIDEO_HEIGHT).</summary>
    public const int FrameHeight = 28;

    /// <summary>Байт на пиксель в кадре (R, G, B).</summary>
    public const int BytesPerPixel = 3;

    /// <summary>Размер кадра в байтах: 16 * 28 * 3 = 1344.</summary>
    public const int FrameByteCount = FrameWidth * FrameHeight * BytesPerPixel;

    /// <summary>
    /// Перекладывает пиксели BGRA32 (раскладка <c>LockBits</c> для
    /// <c>Format32bppArgb</c>: B, G, R, A) в байты кадра прошивки.
    /// </summary>
    /// <param name="bgraPixels">Пиксели построчно, по <paramref name="strideBytes"/> байт на строку.</param>
    /// <param name="width">Ширина в пикселях.</param>
    /// <param name="height">Высота в пикселях.</param>
    /// <param name="strideBytes">Шаг строки источника в байтах (не меньше width*4).</param>
    /// <param name="destination">Буфер кадра длиной ровно width*height*3.</param>
    /// <param name="flipHorizontally">Зеркалить по горизонтали (x -> width-1-x).</param>
    /// <param name="brightness">Яркость 0..maxBrightness, масштабирует каждый канал целочисленно с усечением.</param>
    /// <param name="maxBrightness">Максимальная яркость источника (шкала слайдера UI), должна быть больше нуля.</param>
    public static void Convert(
        ReadOnlySpan<byte> bgraPixels,
        int width,
        int height,
        int strideBytes,
        Span<byte> destination,
        bool flipHorizontally,
        int brightness,
        int maxBrightness)
    {
        ArgumentOutOfRangeException.ThrowIfNegativeOrZero(width);
        ArgumentOutOfRangeException.ThrowIfNegativeOrZero(height);
        ArgumentOutOfRangeException.ThrowIfNegative(strideBytes);
        ArgumentOutOfRangeException.ThrowIfNegativeOrZero(maxBrightness);

        if (strideBytes < width * 4)
        {
            throw new ArgumentException(
                $"strideBytes={strideBytes} меньше минимального для ширины {width}: {width * 4}.",
                nameof(strideBytes));
        }

        int requiredSource = strideBytes * (height - 1) + width * 4;
        if (bgraPixels.Length < requiredSource)
        {
            throw new ArgumentException(
                $"Источник слишком короток: нужно не меньше {requiredSource} байт, есть {bgraPixels.Length}.",
                nameof(bgraPixels));
        }

        int requiredDestination = width * height * BytesPerPixel;
        if (destination.Length != requiredDestination)
        {
            throw new ArgumentException(
                $"Назначение должно быть ровно {requiredDestination} байт, есть {destination.Length}.",
                nameof(destination));
        }

        int scaledBrightness = Math.Clamp(brightness, 0, maxBrightness);

        int k = 0;
        for (int x = 0; x < width; x++)
        {
            int srcX = flipHorizontally ? width - 1 - x : x;
            for (int y = 0; y < height; y++)
            {
                int src = y * strideBytes + srcX * 4;
                // Источник BGRA, кадр прошивки ждёт RGB.
                destination[k++] = Scale(bgraPixels[src + 2], scaledBrightness, maxBrightness);
                destination[k++] = Scale(bgraPixels[src + 1], scaledBrightness, maxBrightness);
                destination[k++] = Scale(bgraPixels[src], scaledBrightness, maxBrightness);
            }
        }
    }

    private static byte Scale(byte channel, int brightness, int maxBrightness)
        => (byte)(channel * brightness / maxBrightness);
}
