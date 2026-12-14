#include "anim.h"

void fxRandCycGlowSetup(EffectInstance &inst, Context &ctx)
{
  inst.st.startSec = ctx.nowSec;
  for (int i = 0; i < ctx.n; i++)
    ctx.scratch.seq[i] = ctx.rng->nextByte();
  glowSetup(ctx.glow, *ctx.rng);
}

void fxRandCycGlowRun(EffectInstance &, Context &ctx)
{
  // Same 125 units/sec advance as RandCyc, plus glow per LED.
  float avg = 125.0f * ctx.dtSec * ctx.speed;
  int whole = (int)avg;
  float frac = avg - (float)whole;
  for (int i = 0; i < ctx.n; i++)
  {
    int step = whole + (ctx.rng->nextFloat01() < frac ? 1 : 0);
    ctx.leds[i] = ctx.palette ? ctx.palette->getPalColor(ctx.scratch.seq[i]) : Color(0);
    ctx.scratch.seq[i] = (uint8_t)(ctx.scratch.seq[i] + step);
    glowLed(ctx.glow, ctx.leds[i], i);
  }
  glowAdvance(ctx.glow, ctx);
}
