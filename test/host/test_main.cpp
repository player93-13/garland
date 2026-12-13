#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "color.h"
#include "palette.h"
#include "validate.h"

static bool eq(Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

static void testColor()
{
  assert(eq(Color(), Color(0, 0, 0)));
  assert(eq(Color(0x112233), Color(0x11, 0x22, 0x33)));

  // fade: subtract with saturation at 0
  Color c(10, 5, 0);
  c.fade(5);
  assert(eq(c, Color(5, 0, 0)));
  c.fade(0);
  assert(eq(c, Color(5, 0, 0)));
  c.fade(255);
  assert(eq(c, Color(0, 0, 0)));

  // brightness: scale, edges
  assert(eq(Color(255, 128, 0).brightness(0), Color(0, 0, 0)));
  assert(eq(Color(255, 128, 0).brightness(255), Color(255, 128, 0)));
  assert(eq(Color(255, 128, 0).brightness(128), Color(128, 64, 0)));

  // interpolate: edges and middle
  Color black(0, 0, 0), white(255, 255, 255);
  assert(eq(black.interpolate(white, 0), black));
  assert(eq(black.interpolate(white, 255), white));
  assert(eq(black.interpolate(white, 128), Color(128, 128, 128)));
  assert(eq(white.interpolate(black, 255), black));

  // gamma: monotonic, gamma(0)=0, gamma(255)=255 for all 256
  int prev = -1;
  for (int v = 0; v < 256; v++)
  {
    Color g((uint8_t)v, (uint8_t)v, (uint8_t)v);
    g.gammaCorrection();
    assert(g.r == g.g && g.g == g.b);
    assert((int)g.r >= prev);
    prev = g.r;
    if (v == 0) assert(g.r == 0);
    if (v == 255) assert(g.r == 255);
  }
}

static void testPalettes()
{
  Palette *pals[] = {&PalRgb, &PalRainbow, &PalRainbowStripe, &PalParty,
                     &PalHeat, &PalFire, &PalIceBlue};
  for (Palette *p : pals)
  {
    assert(p->numColors > 0);
    assert(p->colors != nullptr);
    for (int i = 0; i < 256; i++)
      (void)p->getPalColor((uint8_t)i); // must not crash (ASan/UBSan)
  }

  // B16: empty palette -> black
  Palette empty{0, nullptr};
  for (int v : {0, 1, 128, 255})
    assert(eq(empty.getPalColor((uint8_t)v), Color(0)));
  Palette neg{-1, nullptr};
  assert(eq(neg.getPalColor(128), Color(0)));

  // one-color palette -> that color everywhere
  Color one[] = {Color(0x112233)};
  Palette single{1, one};
  for (int i = 0; i < 256; i++)
    assert(eq(single.getPalColor((uint8_t)i), Color(0x112233)));
}

static void testValidate()
{
  // B1 udpPacketOk
  assert(udpPacketOk(0, 1344));
  assert(udpPacketOk(1344, 1344));
  assert(!udpPacketOk(1345, 1344));
  assert(!udpPacketOk(1, 0));

  // B3 clampPaletteIndex / B19 resolvePaletteIndex
  assert(clampPaletteIndex(0, 8) == 0);
  assert(clampPaletteIndex(3, 8) == 3);
  assert(clampPaletteIndex(7, 8) == 7);
  assert(clampPaletteIndex(-1, 8) == 0);
  assert(clampPaletteIndex(8, 8) == 0);
  assert(clampPaletteIndex(999, 8) == 0);
  assert(clampPaletteIndex(3, 0) == 0);
  assert(resolvePaletteIndex(101, 8, 7) == 7);
  assert(resolvePaletteIndex(999999, 8, 7) == 7);
  assert(resolvePaletteIndex(7, 8, 7) == 7);
  assert(resolvePaletteIndex(100, 8, 7) == 0);
  assert(resolvePaletteIndex(-5, 8, 7) == 0);

  // clampAnimId
  const int known[] = {0, 1, 2, 12, 98, 99, 100, 101};
  assert(clampAnimId(0, known, 8, 101) == 0);
  assert(clampAnimId(98, known, 8, 101) == 98);
  assert(clampAnimId(42, known, 8, 101) == 101);
  assert(clampAnimId(-1, known, 8, 101) == 101);
  assert(clampAnimId(1, nullptr, 0, 101) == 101);

  // B5 clampRoundsCount
  assert(clampRoundsCount(0) == 0);
  assert(clampRoundsCount(10) == 10);
  assert(clampRoundsCount(256) == 256);
  assert(clampRoundsCount(257) == 256);
  assert(clampRoundsCount(10000) == 256);

  // B6 parseWsColor
  Color out(1, 2, 3);
  const uint8_t good[] = "CFF0080";
  assert(parseWsColor(good, 7, out));
  assert(eq(out, Color(255, 0, 128)));
  assert(parseWsColor((const uint8_t *)"Cff0080", 7, out));
  assert(eq(out, Color(255, 0, 128)));
  assert(parseWsColor((const uint8_t *)"CFF0080extra", 12, out));

  Color sentinel(9, 9, 9);
  assert(!parseWsColor(good, 6, sentinel));
  assert(!parseWsColor((const uint8_t *)"XFF0080", 7, sentinel));
  assert(!parseWsColor((const uint8_t *)"CGG0080", 7, sentinel));
  assert(!parseWsColor((const uint8_t *)"CFF00 0", 7, sentinel));
  assert(!parseWsColor(nullptr, 7, sentinel));
  assert(eq(sentinel, Color(9, 9, 9))); // untouched on failure

  // B8 validRow
  assert(validRow(0, 28));
  assert(validRow(27, 28));
  assert(!validRow(28, 28));
  assert(!validRow(-1, 28));
  assert(!validRow(0, 0));

  // B2 hasCapacity (M4)
  assert(hasCapacity(0, 1312));
  assert(hasCapacity(1311, 1312));
  assert(!hasCapacity(1312, 1312));
  assert(!hasCapacity(99999, 1312));
  assert(!hasCapacity(0, 0));

  // B7 clampPaletteCut (M4)
  assert(clampPaletteCut(1) == 1);
  assert(clampPaletteCut(4) == 4);
  assert(clampPaletteCut(0) == 1);
  assert(clampPaletteCut(-3) == 1);

  // B4 clampCustomColorCount (M4)
  assert(clampCustomColorCount(0, 64) == 0);
  assert(clampCustomColorCount(10, 64) == 10);
  assert(clampCustomColorCount(64, 64) == 64);
  assert(clampCustomColorCount(65, 64) == 64);
  assert(clampCustomColorCount(10000, 64) == 64);
  assert(clampCustomColorCount(-5, 64) == 0);
  assert(clampCustomColorCount(5, 0) == 0);
  assert(clampCustomColorCount(5, -1) == 0);
}

int main()
{
  testColor();
  testPalettes();
  testValidate();
  std::printf("host tests OK\n");
  return 0;
}
