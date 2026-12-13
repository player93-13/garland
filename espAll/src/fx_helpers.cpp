#include "anim.h"
#include "validate.h"

void fxInitPositions(uint16_t *positions, int n)
{
  for (int i = 0; i < n; i++)
    positions[i] = (uint16_t)i;
}

void fxShufflePositions(uint16_t *positions, int n, Rng &rng)
{
  for (int i = 0; i < n; i++)
  {
    uint16_t ind = (uint16_t)rng.nextInt(n);
    if (ind != i)
    {
      uint16_t tmp = positions[ind];
      positions[ind] = positions[i];
      positions[i] = tmp;
    }
  }
}

void applySparkleBand(Color *leds, int n, int phase, int dustLength, Color sparkle, Rng &rng)
{
  if (dustLength <= 0)
    return;
  for (int k = phase - dustLength / 2; k < (phase + dustLength / 2); k++)
  {
    if (k >= 0 && k < n)
    {
      int mix = abs(k - phase) * 255 / dustLength + rng.nextInt(-100, 100);
      if (mix < 0)
        mix = 0;
      else if (mix > 255)
        mix = 255;
      leds[k] = sparkle.interpolate(leds[k], (uint8_t)mix);
    }
  }
}

Color fxGradientColor(Palette *palette, int pos, uint8_t colorOffset, int paletteCut, int n)
{
  if (palette == nullptr || n <= 0)
    return Color(0);
  paletteCut = clampPaletteCut(paletteCut); // B7
  uint8_t x = (uint8_t)(((256 * pos / n / paletteCut) + colorOffset) % 256);
  return palette->getPalColor(x);
}
