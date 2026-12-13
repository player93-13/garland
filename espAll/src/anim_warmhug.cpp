#include "anim.h"
#include "color.h"
#include "palette.h"
#include <FastLED.h>

// §8.6: former phase += inc per 40 ms frame (inc 1..2) -> inc/0.04 units/sec.
// Sparkle: former random(120)==0 per frame -> rate 1/(120*0.04) per sec.
void fxWarmHugSetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.phaseF = (float)ctx.rng->nextInt(256);
  st.inc = ctx.rng->nextInt(1, 3);
  st.palCut = 2; // kept from former setup (unused in run, as before)
  st.spawnAcc = 0.0f;
  glowSetup(ctx.glow, *ctx.rng);
}

void fxWarmHugRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.phaseF += (float)st.inc / 0.04f * ctx.dtSec * ctx.speed;
  // Wrap at 1536 = lcm(512 for sin8(phase>>1), 768 for (phase/3)&0xFF): exact
  // semantics preserved, float precision kept over long uptime.
  while (st.phaseF >= 1536.0f)
    st.phaseF -= 1536.0f;
  int phase = (int)st.phaseF;

  for (int i = 0; i < ctx.n; i++)
  {
    uint8_t x = (uint8_t)((i * 256 / ctx.n + phase / 3) & 0xFF);
    Color c = ctx.palette ? ctx.palette->getPalColor(x) : Color(0);
    uint8_t pulse = sin8((uint32_t)((phase >> 1) + (i * 3)));
    int b = min(255, 170 + (pulse >> 1)); // B17: clamp to 255 instead of byte wrap
    ctx.leds[i] = c.brightness((byte)b);
  }

  st.spawnAcc += (1.0f / (120.0f * 0.04f)) * ctx.dtSec * ctx.speed;
  while (st.spawnAcc >= 1.0f)
  {
    st.spawnAcc -= 1.0f;
    int p = ctx.rng->nextInt(ctx.n);
    Color sc = ctx.palette ? ctx.palette->getPalColor(ctx.rng->nextByte()) : Color(0);
    ctx.leds[p].r = (byte)min(255, ctx.leds[p].r + sc.r);
    ctx.leds[p].g = (byte)min(255, ctx.leds[p].g + sc.g);
    ctx.leds[p].b = (byte)min(255, ctx.leds[p].b + sc.b);
  }

  for (int i = 0; i < ctx.n; i++)
    glowLed(ctx.glow, ctx.leds[i], i);
  glowAdvance(ctx.glow, ctx);
}
