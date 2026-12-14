using Xunit;
using VideoBroadcaster.Core;

namespace VideoBroadcaster.Tests;

public class FrameConverterTests
{
    // РСЃС‚РѕС‡РЅРёРє BGRA32: РїРёРєСЃРµР»СЊ (x, y) РєРѕРґРёСЂСѓРµРј С‚Р°Рє, С‡С‚РѕР±С‹ РїРѕСЂСЏРґРѕРє РІ РєР°РґСЂРµ
    // С‡РёС‚Р°Р»СЃСЏ РѕРґРЅРѕР·РЅР°С‡РЅРѕ: R = x*10 + y, G = 100+x, B = 200+y, A = 255.
    private static byte[] MakeBgra(int width, int height, int strideBytes)
    {
        byte[] pixels = new byte[strideBytes * height];
        for (int x = 0; x < width; x++)
        {
            for (int y = 0; y < height; y++)
            {
                int i = y * strideBytes + x * 4;
                pixels[i] = (byte)(200 + y);       // B
                pixels[i + 1] = (byte)(100 + x);   // G
                pixels[i + 2] = (byte)(x * 10 + y); // R
                pixels[i + 3] = 255;               // A
            }
        }

        return pixels;
    }

    [Fact]
    public void Convert_ColumnMajorRgbOrder()
    {
        const int w = 3, h = 2;
        byte[] src = MakeBgra(w, h, w * 4);
        byte[] dst = new byte[w * h * 3];

        FrameConverter.Convert(src, w, h, w * 4, dst, flipHorizontally: false, brightness: 255, maxBrightness: 255);

        // РћР¶РёРґР°РµС‚СЃСЏ x=0 (y=0,1), Р·Р°С‚РµРј x=1, Р·Р°С‚РµРј x=2; РєР°Р¶РґС‹Р№ РїРёРєСЃРµР»СЊ вЂ” R,G,B.
        byte[] expected =
        {
            0, 100, 200, 1, 100, 201,
            10, 101, 200, 11, 101, 201,
            20, 102, 200, 21, 102, 201,
        };
        Assert.Equal(expected, dst);
    }

    [Fact]
    public void Convert_FlipHorizontallyMirrorsXOnly()
    {
        const int w = 3, h = 2;
        byte[] src = MakeBgra(w, h, w * 4);
        byte[] dst = new byte[w * h * 3];

        FrameConverter.Convert(src, w, h, w * 4, dst, flipHorizontally: true, brightness: 255, maxBrightness: 255);

        Assert.Equal(20, dst[0]);  // x=0 Р±РµСЂС‘С‚ РёСЃС…РѕРґРЅС‹Р№ x=2
        Assert.Equal(0, dst[12]);  // x=2 Р±РµСЂС‘С‚ РёСЃС…РѕРґРЅС‹Р№ x=0
        Assert.Equal(200, dst[2]); // y РЅРµ Р·РµСЂРєР°Р»РёС‚СЃСЏ
        Assert.Equal(201, dst[5]);
    }

    [Fact]
    public void Convert_BrightnessScalesWithTruncation()
    {
        // РћРґРёРЅ РїРёРєСЃРµР»СЊ: B=0, G=100, R=255.
        byte[] src = { 0, 100, 255, 255 };
        byte[] dst = new byte[3];

        FrameConverter.Convert(src, 1, 1, 4, dst, flipHorizontally: false, brightness: 128, maxBrightness: 255);

        Assert.Equal(new byte[] { 128, 50, 0 }, dst);
    }

    [Fact]
    public void Convert_BrightnessAboveMaxIsClamped()
    {
        byte[] src = { 10, 20, 30, 255 };
        byte[] dst = new byte[3];

        FrameConverter.Convert(src, 1, 1, 4, dst, flipHorizontally: false, brightness: 999, maxBrightness: 255);

        Assert.Equal(new byte[] { 30, 20, 10 }, dst);
    }

    [Fact]
    public void Convert_RespectsStridePadding()
    {
        const int w = 2, h = 2, stride = 12; // 4 Р±Р°Р№С‚Р° РїР°РґРґРёРЅРіР° РІ РєРѕРЅС†Рµ СЃС‚СЂРѕРєРё
        byte[] src = MakeBgra(w, h, stride);
        byte[] dst = new byte[w * h * 3];

        FrameConverter.Convert(src, w, h, stride, dst, flipHorizontally: false, brightness: 255, maxBrightness: 255);

        byte[] dstPacked = new byte[w * h * 3];
        FrameConverter.Convert(MakeBgra(w, h, w * 4), w, h, w * 4, dstPacked, false, 255, 255);
        Assert.Equal(dstPacked, dst);
    }

    [Theory]
    [InlineData(0, 1, 4)]   // width = 0
    [InlineData(1, 0, 4)]   // height = 0
    public void Convert_RejectsEmptyDimensions(int width, int height, int stride)
    {
        byte[] src = new byte[16];
        byte[] dst = new byte[3];
        Assert.ThrowsAny<ArgumentException>(() =>
            FrameConverter.Convert(src, width, height, stride, dst, false, 255, 255));
    }

    [Fact]
    public void Convert_RejectsShortSource()
    {
        byte[] src = new byte[4];
        byte[] dst = new byte[2 * 2 * 3];
        Assert.Throws<ArgumentException>(() =>
            FrameConverter.Convert(src, 2, 2, 8, dst, false, 255, 255));
    }

    [Fact]
    public void Convert_RejectsWrongDestinationLength()
    {
        byte[] src = MakeBgra(2, 2, 8);
        byte[] dst = new byte[11];
        Assert.Throws<ArgumentException>(() =>
            FrameConverter.Convert(src, 2, 2, 8, dst, false, 255, 255));
    }

    [Fact]
    public void Convert_RejectsZeroMaxBrightness()
    {
        byte[] src = { 0, 0, 0, 255 };
        byte[] dst = new byte[3];
        Assert.ThrowsAny<ArgumentException>(() =>
            FrameConverter.Convert(src, 1, 1, 4, dst, false, 255, 0));
    }

    [Fact]
    public void FrameLayout_MatchesFirmware()
    {
        // РљРѕРЅС‚СЂР°РєС‚ СЃ espAll: VIDEO_WIDTH=16, VIDEO_HEIGHT=28, РєР°РґСЂ С†РµР»РёРєРѕРј РІ UDP.
        Assert.Equal(16, FrameConverter.FrameWidth);
        Assert.Equal(28, FrameConverter.FrameHeight);
        Assert.Equal(1344, FrameConverter.FrameByteCount);
    }
}
