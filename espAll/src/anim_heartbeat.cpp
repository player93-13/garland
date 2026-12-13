#include "anim.h"
#include <cstring>

// §8.6: former radius=(phase/4)%(N+10), phase+=inc per 25 ms frame (inc 1..2).
// At Nref=300 the expansion took (4*300/inc)*0.025 = 30/inc sec (15..30 s, ~20 s
// average) -> expandSec = 30/inc. Radius is now a fraction of N via posF.
// Band width: former 30 px at Nref=300 -> fraction of N.
void fxHeartbeatSetup(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  st.startSec = ctx.nowSec;
  st.phaseF = 0.0f;
  st.posF = 0.0f; // radius in px
  st.pos = ctx.n / 2; // center
  st.inc = ctx.rng->nextInt(1, 3);
  st.palCut = 1;
  glowSetup(ctx.glow, *ctx.rng);
}

void fxHeartbeatRun(EffectInstance &inst, Context &ctx)
{
  FxState &st = inst.st;
  int n = ctx.n;
  float expandSec = 30.0f / (float)st.inc;
  float prevPhase = st.phaseF;
  // Palette phase: former inc per 25 ms frame -> inc/0.025 units/sec.
  st.phaseF += (float)st.inc / 0.025f * ctx.dtSec * ctx.speed;
  // Wrap at 1280 = 80*16: preserves (phase)&0xFF uses and every-80 beat
  // crossings (wrap itself is a multiple of 80), keeps float precision.
  while (st.phaseF >= 1280.0f)
    st.phaseF -= 1280.0f;
  st.posF += (float)n / expandSec * ctx.dtSec * ctx.speed;
  int phase = (int)st.phaseF;
  float span = (float)n + 10.0f;
  float radiusF = st.posF;
  while (radiusF >= span)
    radiusF -= span;
  // Keep posF bounded like the former modulo.
  st.posF = radiusF;

  int bandPx = (int)(30.0f * (float)n / 300.0f);
  if (bandPx < 1)
    bandPx = 1;

  memset(ctx.leds, 0, sizeof(Color) * (size_t)n);

  for (int i = 0; i < n; i++)
  {
    int dist = abs(i - st.pos);
    float d = fabsf((float)dist - radiusF);
    if (d < (float)bandPx)
    {
      int fall = 255 - (int)(d * 255.0f / (float)bandPx);
      if (fall < 0)
        fall = 0;
      uint8_t x = (uint8_t)((i * 3 + phase) & 0xFF);
      Color c = ctx.palette ? ctx.palette->getPalColor(x) : Color(0);
      ctx.leds[i].r = (byte)min(255, ctx.leds[i].r + (c.r * fall) / 255);
      ctx.leds[i].g = (byte)min(255, ctx.leds[i].g + (c.g * fall) / 255);
      ctx.leds[i].b = (byte)min(255, ctx.leds[i].b + (c.b * fall) / 255);
    }
  }

  // Former secondary pulse when (phase % 80)==0: crossing a multiple of 80.
  bool beat = ((int)(prevPhase / 80.0f) != (int)(st.phaseF / 80.0f));
  if (beat)
  {
    int center = st.pos;
    for (int j = -3; j <= 3; j++)
    {
      int idx = center + j;
      if (idx >= 0 && idx < n)
      {
        Color c = ctx.palette ? ctx.palette->getPalColor((uint8_t)(phase + j * 20)) : Color(0);
        ctx.leds[idx].r = (byte)min(255, ctx.leds[idx].r + c.r);
        ctx.leds[idx].g = (byte)min(255, ctx.leds[idx].g + c.g);
        ctx.leds[idx].b = (byte)min(255, ctx.leds[idx].b + c.b);
      }
    }
  }

  for (int i = 0; i < n; i++)
    glowLed(ctx.glow, ctx.leds[i], i);
  glowAdvance(ctx.glow, ctx);
}
