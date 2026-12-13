#include "anim.h"

// Effect table (§8.2). Kept out of anim.cpp so host tests can link the
// registry + effects without the engine/FastLED.
static const EffectDef kEffects[] = {
    {0, "Run", 20, false, &fxRunSetup, &fxRunRun},
    {1, "PixieDust", 20, false, &fxPixieDustSetup, &fxPixieDustRun},
    {2, "PixieDustGrad", 20, false, &fxPixieDustGradSetup, &fxPixieDustGradRun},
    {3, "Sparkr", 20, false, &fxSparkrSetup, &fxSparkrRun},
    {4, "SparkrGrad", 20, false, &fxSparkrGradSetup, &fxSparkrGradRun},
    {5, "RandCyc", 20, false, &fxRandCycSetup, &fxRandCycRun},
    {6, "RandCycGlow", 20, false, &fxRandCycGlowSetup, &fxRandCycGlowRun},
    {7, "Stars", 20, false, &fxStarsSetup, &fxStarsRun},
    {8, "Spread", 20, false, &fxSpreadSetup, &fxSpreadRun},
    {9, "Aurora", 30, false, &fxAuroraSetup, &fxAuroraRun},
    {10, "WarmHug", 40, false, &fxWarmHugSetup, &fxWarmHugRun},
    {11, "Snow", 30, false, &fxSnowSetup, &fxSnowRun},
    {12, "Heartbeat", 25, false, &fxHeartbeatSetup, &fxHeartbeatRun},
    {ANIM_CALIBRATE_ID, "Calibrate", 20, false, &fxCalibrateSetup, &fxCalibrateRun},
    {ANIM_VIDEO_ID, "Video", 0, true, &fxVideoSetup, &fxVideoRun},
    {ANIM_FILL_ID, "Fill", 20, false, &fxFillSetup, &fxFillRun},
    {101, "Off", 20, false, &fxOffSetup, &fxOffRun},
};

static const int kOffIndex = (int)(sizeof(kEffects) / sizeof(kEffects[0])) - 1;

const EffectDef *offEffectDef()
{
  return &kEffects[kOffIndex];
}

const EffectDef *findEffect(int id)
{
  for (const EffectDef &def : kEffects)
  {
    if (def.id == id)
      return &def;
  }
  return offEffectDef(); // unknown id -> Off (former switch default)
}

int effectCount()
{
  return (int)(sizeof(kEffects) / sizeof(kEffects[0]));
}

// Single active instance pool (§8.2): no heap, state reset on every creation.
static EffectInstance g_instance;

EffectInstance *createEffect(int id, const EffectParams &params)
{
  g_instance.def = findEffect(id);
  g_instance.params = params;
  g_instance.st = FxState();
  return &g_instance;
}
