#include "anim.h"

// §8.6: sweepSec=6 + holdSec=6 (former 2N cycle), head width keeps the former
// 2px-at-300 visual width as a fraction of N. Idle sparkles: former
// random(SPARK_PROB)==0 per 20 ms frame -> (1/3)/0.02 attempts/sec.
static const float kSweepSec = 6.0f;
static const float kHeadFrac = 2.0f / 300.0f;

void fxSparkrSetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.posF = 0.0f;
  st.spawnAcc = 0.0f;
  st.curColor = ctx.palette ? ctx.palette->getPalColor(ctx.rng->nextByte()) : Color(0);
  st.prevColor = ctx.palette ? ctx.palette->getPalColor(ctx.rng->nextByte()) : Color(0);
  fxInitPositions(ctx.scratch.positions, ctx.n);
  fxShufflePositions(ctx.scratch.positions, ctx.n, *ctx.rng);
  glowSetup(ctx.glow, *ctx.rng);
}

void fxSparkrRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  int n = ctx.n;
  int head = (int)(kHeadFrac * (float)n);
  if (head < 1)
    head = 1;
  Color sparkle(0xFFFFFF);

  for (int i = 0; i < n; i++)
  {
    uint16_t pos = ctx.scratch.positions[i];

    if (i > st.posF)
    {
      ctx.leds[pos] = st.prevColor;
      glowLed(ctx.glow, ctx.leds[pos], (int)pos);
    }
    else if (i > (st.posF - (float)head))
    {
      ctx.leds[pos] = sparkle; // head: no glow (preserved)
    }
    else
    {
      ctx.leds[pos] = st.curColor;
      glowLed(ctx.glow, ctx.leds[pos], (int)pos);
    }
  }
  glowAdvance(ctx.glow, ctx);

  if (st.posF > (float)n)
  {
    st.spawnAcc += (1.0f / (float)SPARK_PROB) / 0.02f * ctx.dtSec * ctx.speed;
    while (st.spawnAcc >= 1.0f)
    {
      st.spawnAcc -= 1.0f;
      int sparks = n / 256 + 1;
      for (int s = 0; s < sparks; s++)
      {
        int k = ctx.rng->nextInt(n);
        ctx.leds[k] = sparkle;
      }
    }
  }

  st.posF += (float)n / kSweepSec * ctx.dtSec * ctx.speed;
  if (st.posF > 2.0f * (float)n)
  {
    st.posF = 0;
    st.prevColor = st.curColor;
    byte x = 0;
    if (ctx.palette)
    {
      while (st.prevColor.isCloseTo(st.curColor) && x++ < 50)
        st.curColor = ctx.palette->getPalColor(ctx.rng->nextByte());
    }
    fxShufflePositions(ctx.scratch.positions, n, *ctx.rng);
  }
}
