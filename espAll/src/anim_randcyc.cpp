#include "anim.h"

// §8.6: former seq[i] += (rngb()>>6)+1 per 20 ms frame (avg 2.5/frame)
// -> 125 palette units/sec through dt.
static void randCycAdvance(FxState &st, Context &ctx)
{
  float avg = 125.0f * ctx.dtSec * ctx.speed;
  int whole = (int)avg;
  float frac = avg - (float)whole;
  for (int i = 0; i < ctx.n; i++)
  {
    int step = whole + (ctx.rng->nextFloat01() < frac ? 1 : 0);
    ctx.leds[i] = ctx.palette ? ctx.palette->getPalColor(ctx.scratch.seq[i]) : Color(0);
    ctx.scratch.seq[i] = (uint8_t)(ctx.scratch.seq[i] + step);
  }
  (void)st;
}

void fxRandCycSetup(EffectInstance &inst, Context &ctx)
{
  inst.st.startSec = ctx.nowSec;
  for (int i = 0; i < ctx.n; i++)
    ctx.scratch.seq[i] = ctx.rng->nextByte();
}

void fxRandCycRun(EffectInstance &inst, Context &ctx)
{
  randCycAdvance(inst.st, ctx);
}
