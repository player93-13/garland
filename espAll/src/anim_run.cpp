#include "anim.h"

// §8.6: steps-per-pixel -> cyclesPerStrip = oldInc * 300 / 256; scroll 50 palette
// units/sec (formerly pos++ per 20 ms frame). Direction (sign) from the former inc.
void fxRunSetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.posF = 0.0f;
  int magnitude = 1 + (ctx.rng->nextByte() >> 5); // 1..8, as before
  st.inc = magnitude;
  if (ctx.rng->nextInt(10) > 5)
    st.inc = -st.inc;
  float cyclesPerStrip = (float)magnitude * 300.0f / 256.0f;
  int sign = st.inc < 0 ? -1 : 1;
  st.auxF = sign * cyclesPerStrip * 256.0f / (float)ctx.n; // palette units per pixel
}

void fxRunRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.posF += 50.0f * ctx.dtSec * ctx.speed;
  if (st.posF >= 256.0f)
    st.posF -= 256.0f;
  float p = st.posF;
  for (int i = 0; i < ctx.n; i++)
  {
    float v = p;
    while (v >= 256.0f)
      v -= 256.0f;
    while (v < 0.0f)
      v += 256.0f;
    ctx.leds[i] = ctx.palette ? ctx.palette->getPalColor((uint8_t)v) : Color(0);
    p += st.auxF;
  }
}
