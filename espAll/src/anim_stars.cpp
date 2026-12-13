#include "anim.h"
#include <cstring>

// seq keeps phases: 0..127 increasing, 128..255 decreasing, ends at 255 (steady off)
// ledstmp keeps color of stars
// §8.6: lifeSec = 2.54 s (127 former 2-steps at 20 ms => 100 phase units/s).
// Spawn attempts/sec keep the former per-1000px density:
//   attempts = (1/avgInc) * (1/0.02) * (N/300), avgInc in {1,2} from setup.

void fxStarsSetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.acc = 0.0f;
  st.spawnAcc = 0.0f;
  st.inc = ctx.rng->nextInt(1, 3); // (average) interval between new stars, as before
  memset(ctx.scratch.seq, 255, (size_t)ctx.n);
}

void fxStarsRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  // Fractional fixed step: 100 phase units/sec carried across frames.
  float stepsF = 100.0f * ctx.dtSec * ctx.speed + st.acc;
  int steps = (int)stepsF;
  st.acc = stepsF - (float)steps;

  for (int i = 0; i < ctx.n; i++)
  {
    byte phi = ctx.scratch.seq[i];
    if (phi < 254)
    {
      Color col = ctx.scratch.ledstmp[i];
      if (phi <= 127)
      {
        ctx.leds[i] = col.brightness((byte)min(255, phi << 1));
      }
      else
      {
        ctx.leds[i] = col.brightness((byte)min(255, (255 - phi) << 1));
      }
      int next = (int)phi + steps;
      ctx.scratch.seq[i] = (byte)(next > 255 ? 255 : next);
    }
    else
    {
      ctx.leds[i] = Color(0);
    }
  }

  float attemptsPerSec = (1.0f / (float)st.inc) * 50.0f * ((float)ctx.n / 300.0f);
  st.spawnAcc += attemptsPerSec * ctx.dtSec * ctx.speed;
  while (st.spawnAcc >= 1.0f)
  {
    st.spawnAcc -= 1.0f;
    int pos = ctx.rng->nextInt(ctx.n);
    if (ctx.scratch.seq[pos] > 250)
    {
      ctx.scratch.seq[pos] = 0;
      ctx.scratch.ledstmp[pos] = ctx.palette ? ctx.palette->getPalColor(ctx.rng->nextByte()) : Color(0);
    }
  }
}
