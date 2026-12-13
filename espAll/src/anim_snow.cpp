#include "anim.h"
#include <cstring>

// §8.6: fall velocity = crossing Nref=300 px in ~6 s (50 px/s at the reference
// length), scaled by N/300 so crossing time is length-independent.
// *** VISUAL RECHECK PARAMETER (owner) ***: kFallPxPerSecAtRef and the spawn
// rate below need the owner's eye on real hardware; they are named constants
// precisely so they can be tuned without code archaeology.
// Former spawn: random(6)==0 per 30 ms frame -> 1/(6*0.03) per sec, pos in [0,N/6).
// Flake positions (1/16 px fixed point) live in scratch.positions (engine-owned);
// st.pos is the active flake count. Former per-cell life/brightness quantization
// collapses to full-white flakes at sub-frame-dt speeds.
static const float kFallPxPerSecAtRef = 50.0f;
static const float kSpawnPerSec = 1.0f / (6.0f * 0.03f);

void fxSnowSetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.pos = 0; // active flake count
  st.spawnAcc = 0.0f;
  memset(ctx.scratch.seq, 0, (size_t)ctx.n);
  memset(ctx.scratch.ledstmp, 0, sizeof(Color) * (size_t)ctx.n);
}

void fxSnowRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  int n = ctx.n;
  float velocity = kFallPxPerSecAtRef * ((float)n / 300.0f); // px/sec
  float step16 = velocity * 16.0f * ctx.dtSec * ctx.speed;

  memset(ctx.leds, 0, sizeof(Color) * (size_t)n);

  int alive = 0;
  for (int k = 0; k < st.pos; k++)
  {
    int p16 = (int)ctx.scratch.positions[k] + (int)step16;
    int idx = p16 >> 4;
    if (idx < n)
    {
      ctx.scratch.positions[alive++] = (uint16_t)p16;
      ctx.leds[idx].r = (byte)min(255, ctx.leds[idx].r + 255);
      ctx.leds[idx].g = (byte)min(255, ctx.leds[idx].g + 255);
      ctx.leds[idx].b = (byte)min(255, ctx.leds[idx].b + 255);
    }
  }
  st.pos = alive;

  st.spawnAcc += kSpawnPerSec * ctx.dtSec * ctx.speed;
  while (st.spawnAcc >= 1.0f)
  {
    st.spawnAcc -= 1.0f;
    if (st.pos < n)
    {
      int p = ctx.rng->nextInt(max(1, n / 6)); // spawn near start ("top"), as before
      ctx.scratch.positions[st.pos++] = (uint16_t)(p << 4);
    }
  }

  for (int i = 0; i < n; i++)
    glowLed(ctx.glow, ctx.leds[i], i);
  glowAdvance(ctx.glow, ctx);
}
