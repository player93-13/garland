#include "anim.h"

// §8.6: shift 1 px/frame at the 20 ms base -> 50 fixed steps/sec through dt.
// Tail: former 2..14 px at Nref=300 -> fraction of N. Spawn: former
// random(|inc|)==0 per frame -> rate 1/(|inc|*0.02) per sec.
// NOTE (B11, отложен §8.4): launchpos is 0 for BOTH directions in the former
// code; preserved 1:1 here on purpose, fixed only by a separate owner decision.
static const float kStepPerSec = 50.0f; // 1 px per 20 ms base frame

void fxFlySetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.acc = 0.0f;
  st.spawnAcc = 0.0f;
  st.phase = 0;
  // pos = tail length in px: former random(2,15) at Nref=300, scaled to N.
  int tailAtRef = ctx.rng->nextInt(2, 15);
  st.pos = (int)((float)tailAtRef * (float)ctx.n / 300.0f);
  if (st.pos < 1)
    st.pos = 1;
  st.inc = ctx.rng->nextInt(5, 15);
  if (ctx.rng->nextInt(10) > 5)
    st.inc = -st.inc;
}

static void flyStep(FxState &st, Context &ctx)
{
  byte launchpos;
  if (st.inc > 0)
  {
    launchpos = 0;
    for (int i = 1; i < ctx.n; i++)
      ctx.leds[i - 1] = ctx.leds[i];
  }
  else
  {
    launchpos = 0; // preserved B11 behaviour (was 0 in both branches)
    for (int i = ctx.n - 2; i >= 0; i--)
      ctx.leds[i + 1] = ctx.leds[i];
  }

  // Former integer scaling by phase/pos (pos>=1 after setup; guard anyway).
  int tail = st.pos > 0 ? st.pos : 1;
  ctx.leds[launchpos] = Color((int)st.curColor.r * st.phase / tail,
                              (int)st.curColor.g * st.phase / tail,
                              (int)st.curColor.b * st.phase / tail);
  if (st.phase > 0)
    st.phase--;
}

void fxFlyRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;

  float stepsF = kStepPerSec * ctx.dtSec * ctx.speed + st.acc;
  int steps = (int)stepsF;
  st.acc = stepsF - (float)steps;

  float ratePerSec = 1.0f / ((float)abs(st.inc) * 0.02f);
  st.spawnAcc += ratePerSec * ctx.dtSec * ctx.speed;

  for (int s = 0; s < steps; s++)
  {
    if (st.spawnAcc >= 1.0f)
    {
      st.spawnAcc -= 1.0f;
      st.curColor = ctx.palette ? ctx.palette->getPalColor(ctx.rng->nextByte()) : Color(0);
      st.phase = st.pos;
    }
    flyStep(st, ctx);
  }
  if (steps == 0 && st.spawnAcc >= 1.0f)
  {
    // Sub-step frame: still consume a spawn like the former per-frame check.
    st.spawnAcc -= 1.0f;
    st.curColor = ctx.palette ? ctx.palette->getPalColor(ctx.rng->nextByte()) : Color(0);
    st.phase = st.pos;
  }
}
