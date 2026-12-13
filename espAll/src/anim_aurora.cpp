#include "anim.h"
#include "color.h"
#include "palette.h"
#include <FastLED.h>

// §8.6: former comet speed 1..2 px per 30 ms frame at Nref=300
// (33..66 px/s -> crossingSec 9..4.5 s). Tail: former 6 px at 300 -> fraction of N.
#define AURORA_SPEED_MIN 1
#define AURORA_SPEED_MAX 4

void fxAuroraSetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.phaseF = (float)ctx.rng->nextInt(256);
  st.posF = (float)ctx.rng->nextInt(ctx.n);
  st.inc = ctx.rng->nextInt(AURORA_SPEED_MIN, AURORA_SPEED_MAX); // 1..3
  st.palCut = ctx.rng->nextInt(1, 4); // kept from former setup (unused in run, as before)
  // px/sec at Nref=300 was ((inc>1)?inc-1:1)/0.03; scale to current N:
  // crossingSec = 300 / that speed, velocity = N / crossingSec.
  float pxPerSecAtRef = (float)((st.inc > 1) ? (st.inc - 1) : 1) / 0.03f;
  float crossingSec = 300.0f / pxPerSecAtRef;
  st.auxF = (float)ctx.n / crossingSec;
  glowSetup(ctx.glow, *ctx.rng);
}

void fxAuroraRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  int n = ctx.n;
  int tailLen = (int)(6.0f * (float)n / 300.0f);
  if (tailLen < 1)
    tailLen = 1;

  // Palette phase: former inc per 30 ms frame -> inc/0.03 units/sec.
  st.phaseF += (float)st.inc / 0.03f * ctx.dtSec * ctx.speed;
  // Wrap at 512: preserves sin8 (period 256) and (phase/2)&0xFF (period 512)
  // exactly, and keeps float precision over weeks of uptime (byte phase before).
  while (st.phaseF >= 512.0f)
    st.phaseF -= 512.0f;
  st.posF += st.auxF * ctx.dtSec * ctx.speed;
  if (st.posF >= (float)n)
    st.posF -= (float)n;
  int phase = (int)st.phaseF;
  int pos = (int)st.posF;

  for (int i = 0; i < n; i++)
  {
    uint8_t wave = sin8((uint32_t)(i * 6 + phase));
    uint8_t x = (uint8_t)((i * 256 / n + phase / 2) & 0xFF);
    Color c = ctx.palette ? ctx.palette->getPalColor(x) : Color(0);
    uint8_t b = (uint8_t)(110 + (wave >> 1)); // 110..~235
    ctx.leds[i] = c.brightness(b);
  }

  for (int t = 0; t < tailLen; t++)
  {
    int idx = pos - t;
    if (idx < 0)
      idx += n;
    Color c = ctx.palette ? ctx.palette->getPalColor((uint8_t)((phase + t * 32) & 0xFF)) : Color(0);
    int b = 255 - t * (255 / tailLen);
    int nr = ctx.leds[idx].r + (c.r * b) / 255;
    int ng = ctx.leds[idx].g + (c.g * b) / 255;
    int nb = ctx.leds[idx].b + (c.b * b) / 255;
    ctx.leds[idx].r = (nr > 255) ? 255 : (byte)nr;
    ctx.leds[idx].g = (ng > 255) ? 255 : (byte)ng;
    ctx.leds[idx].b = (nb > 255) ? 255 : (byte)nb;
  }

  for (int i = 0; i < n; i++)
    glowLed(ctx.glow, ctx.leds[i], i);
  glowAdvance(ctx.glow, ctx);
}
