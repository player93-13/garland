#include "anim.h"

typedef signed char sint8_t;

void glowSetup(Glow &glow, Rng &rng)
{
  // Former per-frame values at a 20 ms base period, in units/second (§8.6):
  // braPhaseSpd was random(3,8) per frame -> 150..350/s.
  glow.phase = (float)rng.nextInt(256);
  glow.phasePerSec = (float)rng.nextInt(150, 351);
  glow.freq = rng.nextInt(40, 120); // spatial frequency: as before, per pixel
}

void glowLed(Glow &glow, Color &color, int i)
{
  int bra = (sint8_t)((int)glow.phase + i * glow.freq);
  bra = BRA_OFFSET + (abs(bra) >> BRA_AMP_SHIFT);
  if (bra > 255)
    bra = 255;
  if (bra < 0)
    bra = 0;
  color = color.brightness((uint8_t)bra);
}

void glowApplyLed(Glow &glow, Color *leds, int i)
{
  glowLed(glow, leds[i], i);
}

void glowAdvance(Glow &glow, const Context &ctx)
{
  glow.phase += glow.phasePerSec * ctx.dtSec * ctx.speed;
  // Keep the byte-phase semantics of the former braPhase (wraps at 256).
  while (glow.phase >= 256.0f)
    glow.phase -= 256.0f;
  while (glow.phase < 0.0f)
    glow.phase += 256.0f;
}
