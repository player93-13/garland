#include "anim.h"
#include "color.h"
#include "palette.h"

// §8.6: same timing as PixieDust: sweepSec=6, holdSec=18, dust = 20/300 of N.
static const float kSweepSec = 6.0f;
static const float kDustFrac = 20.0f / 300.0f;

void fxPixieDustGradSetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.curOff = 128;
  st.prevOff = 0;
  st.palCut = ctx.rng->nextInt(1, 4);
  st.inc = ctx.rng->nextInt(2) * 2 - 1;
  int dust = (int)(kDustFrac * (float)ctx.n);
  st.auxF = (float)dust;
  st.posF = st.inc > 0 ? -(float)dust / 2.0f : (float)ctx.n + (float)dust / 2.0f;
  glowSetup(ctx.glow, *ctx.rng);
}

void fxPixieDustGradRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  int n = ctx.n;
  int dust = (int)st.auxF;
  float step = (float)n / kSweepSec * ctx.dtSec * ctx.speed;

  if (st.inc > 0)
  {
    for (int i = 0; i < n; i++)
    {
      ctx.leds[i] = (i > st.posF) ? fxGradientColor(ctx.palette, i, st.prevOff, st.palCut, n)
                                  : fxGradientColor(ctx.palette, i, st.curOff, st.palCut, n);
      glowLed(ctx.glow, ctx.leds[i], i);
    }
    st.posF += step;
    if (st.posF >= 4.0f * (float)n)
    {
      st.posF = -(float)dust / 2.0f;
      st.prevOff = st.curOff;
      st.curOff = ctx.rng->nextByte();
    }
  }
  else
  {
    for (int i = 0; i < n; i++)
    {
      ctx.leds[i] = (i < st.posF) ? fxGradientColor(ctx.palette, i, st.prevOff, st.palCut, n)
                                  : fxGradientColor(ctx.palette, i, st.curOff, st.palCut, n);
      glowLed(ctx.glow, ctx.leds[i], i);
    }
    st.posF -= step;
    if (st.posF <= -3.0f * (float)n)
    {
      st.posF = (float)n + (float)dust / 2.0f;
      st.prevOff = st.curOff;
      st.curOff = ctx.rng->nextByte();
    }
  }
  glowAdvance(ctx.glow, ctx);

  applySparkleBand(ctx.leds, n, (int)st.posF, dust, Color(0xFFFFFF), *ctx.rng);
}
