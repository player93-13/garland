#include "anim.h"
#include <cstring>

// §8.6: radiusFrac = 50/300 of N, expandSec = 1.0 (former 50 steps at 20 ms),
// spawn interval = former inc * 20 ms -> rate 1/(inc*0.02) per sec.
// seq[i] stays the quantized life countdown (50 steps over expandSec);
// ledstmp[i] fades by elapsed life fraction.
static const float kRadiusFrac = 50.0f / 300.0f;
static const float kExpandSec = 1.0f;
static const int kLifeSteps = 50;

void fxSpreadSetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.acc = 0.0f;
  st.spawnAcc = 0.0f;
  st.inc = ctx.rng->nextInt(2, 8);
  memset(ctx.scratch.seq, 0, (size_t)ctx.n);
  memset(ctx.scratch.ledstmp, 0, sizeof(Color) * (size_t)ctx.n);
}

void fxSpreadRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  int n = ctx.n;
  int maxWidth = (int)(kRadiusFrac * (float)n);

  // Fixed-step accumulator over real dt: 50 life steps per expandSec.
  float stepsF = ((float)kLifeSteps / kExpandSec) * ctx.dtSec * ctx.speed + st.acc;
  int steps = (int)stepsF;
  st.acc = stepsF - (float)steps;

  memset(ctx.leds, 0, sizeof(Color) * (size_t)n);

  for (int i = 0; i < n; i++)
  {
    if (ctx.scratch.seq[i] > 0)
    {
      int remain = ctx.scratch.seq[i];
      float progress = 1.0f - (float)remain / (float)kLifeSteps;
      int width = (int)(progress * (float)maxWidth);
      int start = max(0, i - width);
      int end = min(n - 1, i + width);
      for (int j = start; j <= end; j++)
      {
        Color c = ctx.scratch.ledstmp[i];
        uint16_t t = (uint16_t)(ctx.leds[j].r + c.r);
        ctx.leds[j].r = (t > 255) ? 255 : (byte)t;
        t = (uint16_t)(ctx.leds[j].g + c.g);
        ctx.leds[j].g = (t > 255) ? 255 : (byte)t;
        t = (uint16_t)(ctx.leds[j].b + c.b);
        ctx.leds[j].b = (t > 255) ? 255 : (byte)t;
      }
      for (int s = 0; s < steps; s++)
        ctx.scratch.ledstmp[i].fade(255 / kLifeSteps);
      int next = remain - steps;
      ctx.scratch.seq[i] = (byte)(next > 0 ? next : 0);
    }
  }

  float ratePerSec = 1.0f / ((float)st.inc * 0.02f);
  st.spawnAcc += ratePerSec * ctx.dtSec * ctx.speed;
  while (st.spawnAcc >= 1.0f)
  {
    st.spawnAcc -= 1.0f;
    int pos = ctx.rng->nextInt(n);
    ctx.scratch.ledstmp[pos] = ctx.palette ? ctx.palette->getPalColor(ctx.rng->nextByte()) : Color(0);
    ctx.scratch.seq[pos] = kLifeSteps;
  }
}
