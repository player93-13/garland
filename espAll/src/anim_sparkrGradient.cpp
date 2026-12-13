#include "anim.h"

// §8.6: sweepSec=6 + holdSec=6, head = 2/300 of N (as Sparkr).
// NOTE: unlike Sparkr, the head here DID get glow in the former code; preserved.
static const float kSweepSec = 6.0f;
static const float kHeadFrac = 2.0f / 300.0f;

void fxSparkrGradSetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.posF = 0.0f;
  st.spawnAcc = 0.0f;
  st.curOff = 127;
  st.prevOff = 0;
  st.palCut = ctx.rng->nextInt(1, 4);
  fxInitPositions(ctx.scratch.positions, ctx.n);
  fxShufflePositions(ctx.scratch.positions, ctx.n, *ctx.rng);
  glowSetup(ctx.glow, *ctx.rng);
}

void fxSparkrGradRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  int n = ctx.n;
  int head = (int)(kHeadFrac * (float)n);
  if (head < 1)
    head = 1;
  Color sparkle(0xFFFFFF);

  for (int i = 0; i < n; i++)
  {
    int pos = ctx.scratch.positions[i];
    ctx.leds[pos] = (i > st.posF)
                        ? fxGradientColor(ctx.palette, pos, st.prevOff, st.palCut, n)
                        : (i > (st.posF - (float)head))
                              ? sparkle
                              : fxGradientColor(ctx.palette, pos, st.curOff, st.palCut, n);
    glowLed(ctx.glow, ctx.leds[pos], pos);
  }
  glowAdvance(ctx.glow, ctx);

  if (st.posF > (float)n)
  {
    st.spawnAcc += (1.0f / (float)SPARK_PROB) / 0.02f * ctx.dtSec * ctx.speed;
    while (st.spawnAcc >= 1.0f)
    {
      st.spawnAcc -= 1.0f;
      int i = ctx.rng->nextInt(n);
      ctx.leds[i] = sparkle;
    }
  }

  st.posF += (float)n / kSweepSec * ctx.dtSec * ctx.speed;
  if (st.posF > 2.0f * (float)n)
  {
    st.posF = 0;
    st.prevOff = st.curOff;
    st.curOff = ctx.rng->nextByte();
    fxShufflePositions(ctx.scratch.positions, n, *ctx.rng);
  }
}
