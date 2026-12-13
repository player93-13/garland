#include "anim.h"
#include "color.h"
#include "palette.h"

// §8.6: sweepSec=6 to cross the strip, holdSec=18 (former proportions 1:3 of 4N
// at 1 px/20 ms frame). DUST_LENGTH 20px at Nref=300 -> fraction 20/300 of N.
static const float kSweepSec = 6.0f;
static const float kDustFrac = 20.0f / 300.0f;

void fxPixieDustSetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.curColor = ctx.palette ? ctx.palette->getPalColor(ctx.rng->nextByte()) : Color(0);
  st.prevColor = ctx.palette ? ctx.palette->getPalColor(ctx.rng->nextByte()) : Color(0);
  st.inc = ctx.rng->nextInt(2) * 2 - 1;
  int dust = (int)(kDustFrac * (float)ctx.n);
  st.auxF = (float)dust;
  st.posF = st.inc > 0 ? -(float)dust / 2.0f : (float)ctx.n + (float)dust / 2.0f;
  glowSetup(ctx.glow, *ctx.rng);
}

void fxPixieDustRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  int n = ctx.n;
  int dust = (int)st.auxF;
  float step = (float)n / kSweepSec * ctx.dtSec * ctx.speed;

  if (st.inc > 0)
  {
    for (int i = 0; i < n; i++)
    {
      ctx.leds[i] = (i > st.posF) ? st.prevColor : st.curColor;
      glowLed(ctx.glow, ctx.leds[i], i);
    }
    st.posF += step;
    if (st.posF >= 4.0f * (float)n)
    {
      st.posF = -(float)dust / 2.0f;
      st.prevColor = st.curColor;
      st.curColor = ctx.palette ? ctx.palette->getPalColor(ctx.rng->nextByte()) : Color(0);
    }
  }
  else
  {
    for (int i = 0; i < n; i++)
    {
      ctx.leds[i] = (i < st.posF) ? st.prevColor : st.curColor;
      glowLed(ctx.glow, ctx.leds[i], i);
    }
    st.posF -= step;
    if (st.posF <= -3.0f * (float)n)
    {
      st.posF = (float)n + (float)dust / 2.0f;
      st.prevColor = st.curColor;
      byte x = 0;
      if (ctx.palette)
      {
        while (st.prevColor.isCloseTo(st.curColor) && x++ < 50)
          st.curColor = ctx.palette->getPalColor(ctx.rng->nextByte());
      }
    }
  }
  glowAdvance(ctx.glow, ctx);

  applySparkleBand(ctx.leds, n, (int)st.posF, dust, Color(0xFFFFFF), *ctx.rng);
}
