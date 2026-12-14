#include <FastLED.h>
#include "color.h"
#include "palette.h"
#include "anim.h"
#include "config.h"
#include "validate.h"
#include "engine_commands.h"

Color PalCustom_[kCustomPaletteCapacity];
Palette PalCustom = { 1, PalCustom_ };

Color *leds;
CRGB leds_FastLed[LEDS_ALL];

// Video double buffer lives in Anim::videoExchange_ (engine-owned, E3).

uint16_t frames = 0;
unsigned long secTime;

Palette * pals[PALS] = {&PalRgb, &PalRainbow, &PalRainbowStripe, &PalParty, &PalHeat, &PalFire, &PalIceBlue, &PalCustom};

Anim::Anim()
{
  leds = leds1;
  nextms = millis();
  lastms = nextms;
  ctx.n = LEDS_ALL;
  ctx.leds = leds;
  ctx.palette = nullptr;
  ctx.rng = &rng;
  ctx.video = &videoExchange_.readableMutable();
  ctx.scratch.seq = seq;
  ctx.scratch.positions = positions;
  ctx.scratch.ledstmp = ledstmp;
  ctx.powerOff = &off;
}

void Anim::setPalette(Palette * pal) {
  this->palette = pal;
  ctx.palette = pal;
  // Formerly setUpOnPalChange was true for every effect: a palette change
  // re-runs setup. needsSetup makes the setAnim->setPalette->doSetUp order
  // irrelevant (setup runs exactly once for that sequence).
  if (inst != nullptr) {
    performSetup();
  } else {
    needsSetup = true;
  }
}

void Anim::setPaletteById(int id)
{
  this->setPalette(pals[clampPaletteIndex(id, PALS)]);
}

bool Anim::run()
{
  if (off) {
    digitalWrite(PIN_PS_ON, HIGH);
    return false;
  }
  else {
    digitalWrite(PIN_PS_ON, LOW);
  }

  // B9: one captured now; all deadline comparisons via signed wrap-safe diff.
  unsigned long now = millis();
  uint16_t period = inst != nullptr ? inst->def->periodMs : 20;
  if ((int32_t)(uint32_t)(now - nextms) < 0 || off || (runWallVideo && !videoExchange_.ready())) {
    return false;
  }

  nextms = now + (runWallVideo ? 0 : period);

  if ((int32_t)(uint32_t)(now - secTime) > 0)
  {
    Serial.print("fps: ");
    Serial.println(frames);
    frames = 0;
    secTime = now + 1000; // from now, not += 1000 (no accumulated drift)
  }
  frames++;

  if (inst != nullptr)
  {
    if (needsSetup) {
      performSetup();
    }
    unsigned long dtMs = now - lastms;
    lastms = now;
    ctx.nowSec = (float)now / 1000.0f;
    // Clamp dt: after a long pause (e.g. Off power-down) the first frame must
    // not jump effects by hours of accumulated steps.
    unsigned long dtClamped = dtMs > 100 ? 100 : dtMs;
    ctx.dtSec = dtClamped > 0 ? (float)dtClamped / 1000.0f : (float)period / 1000.0f;
    ctx.speed = inst->params.speed;
    ctx.leds = leds;
    // Pin the readable frame for this render and consume the ready flag up
    // front: a packet published during the render sets it again for the
    // next frame instead of being silently cleared afterwards.
    ctx.video = &videoExchange_.readableMutable();
    if (runWallVideo)
      videoExchange_.clearReady();
    if (inst->def->run != nullptr) {
      inst->def->run(*inst, ctx);
    }
    // Off effect signals via ctx.powerOff: this frame still renders (as
    // before); the next run() call returns early with PIN_PS_ON HIGH.
  }

  int transc = 0;
  bool tran = (int32_t)(uint32_t)(now - transms) < 0;

  if (tran)
  {
    transc = (int32_t)(uint32_t)(transms - now) * 255 / TRANSITION_MS;
  }

  Color * leds_prev = (leds == leds1) ? leds2 : leds1;

  for (int i = 0; i < LEDS_ALL; i++)
  {
    Color c = leds[i];

    if (tran)  //transition is in progress
    {
      c = c.interpolate(leds_prev[i], transc);
    }

    if (!runWallVideo) {
      c.gammaCorrection();
    }

    if(i >= GARL && i < STAR + GARL) //смена порядка цветов, и обратный ход для звезды
    {
      leds_FastLed[(STAR + GARL) - (i - GARL) - 1] = CRGB(c.g, c.r, c.b);
    }
    else
    {
      leds_FastLed[i] = CRGB(c.r, c.g, c.b);
    }
  }

  FastLED.show();

  return true;
}

void Anim::performSetup()
{
  transms = millis() + TRANSITION_MS;

  //switch operation buffers (for transition to operate)
  if (leds == leds1) {
    leds = leds2;
  } else {
    leds = leds1;
  }
  ctx.leds = leds;
  ctx.nowSec = (float)millis() / 1000.0f;
  ctx.speed = inst != nullptr ? inst->params.speed : 1.0f;
  ctx.palette = palette;
  ctx.video = &videoExchange_.readableMutable();

  if (inst != nullptr && inst->def->setup != nullptr) {
    inst->def->setup(*inst, ctx);
  }
  needsSetup = false;
}

void Anim::doSetUp()
{
  if (needsSetup) {
    performSetup();
  }
}

void Anim::setAnim(byte animInd)
{
  setAnim(animInd, EffectParams());
}

void Anim::setAnim(byte animInd, const EffectParams &params)
{
  EffectParams clamped = params;
  clamped.speed = clampSpeed(clamped.speed);
  off = false;
  inst = createEffect(animInd, clamped); // unknown id -> Off def (registry)
  runWallVideo = inst->def->isVideoWall;
  needsSetup = true;
}

Anim anim = Anim();

void AnimSetup(GarlandApp &app)
{
  // Segment pins come from the Board table itself (constexpr subscript is a
  // valid template argument), so LedSegment::pin is the single source.
  FastLED.addLeds<APA106, board::kLedSegments[0].pin, GRB>(leds_FastLed, board::kLedSegments[0].offset, board::kLedSegments[0].count);
  FastLED.addLeds<APA106, board::kLedSegments[1].pin, GRB>(leds_FastLed, board::kLedSegments[1].offset, board::kLedSegments[1].count);
  FastLED.addLeds<APA106, board::kLedSegments[2].pin, GRB>(leds_FastLed, board::kLedSegments[2].offset, board::kLedSegments[2].count);
  FastLED.addLeds<APA106, board::kLedSegments[3].pin, GRB>(leds_FastLed, board::kLedSegments[3].offset, board::kLedSegments[3].count);

  // Config was already loaded by the composition root (main.cpp order).
  static const int kKnownAnimIds[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 98, 99, 100, 101};
  EffectParams bootParams;
  bootParams.speed = app.state.speed; // clamped by setAnim
  app.anim.setAnim((byte)clampAnimId(app.state.animId, kKnownAnimIds, 17, 101), bootParams);
  app.anim.setPaletteById(resolvePaletteIndex(app.state.palId, PALS, PALCUSTOM_ID));
  app.anim.doSetUp();
}

void AnimApplyCommands(GarlandApp &app)
{
  // Engine thread only. Data (custom colors, rounds) is copied straight into
  // engine storage under the mailbox lock; the effect switch (setup, buffer
  // swap, possible LoadCalibration file read) runs after the lock is released.
  bool hasEffect = false;
  bool setPalette = true;
  int animId = 101;
  int palIndex = 0;
  float speed = kSpeedDefault;

  bool consumed = app.commands.consume([&](const EngineCommand &cmd) {
    if (cmd.hasCustomPalette)
    {
      for (int i = 0; i < cmd.customCount; i++)
        app.customColors[i] = cmd.customColors[i];
      app.customPalette.numColors = cmd.customCount;
    }
    if (cmd.hasRounds)
    {
      for (uint16_t i = 0; i < cmd.roundsCount; i++)
        app.rounds[i] = cmd.rounds[i];
      app.roundsCount = cmd.roundsCount;
    }
    hasEffect = cmd.hasEffect;
    setPalette = cmd.setPalette;
    animId = cmd.animId;
    palIndex = cmd.palIndex;
    speed = cmd.speed;
  });

  if (!consumed || !hasEffect)
    return;

  EffectParams params;
  params.speed = speed; // clamped by setAnim
  app.anim.setAnim((byte)animId, params);
  if (setPalette)
    app.anim.setPaletteById(palIndex);
}

Color Anim::leds1[LEDS_ALL];
Color Anim::leds2[LEDS_ALL];
Color Anim::ledstmp[LEDS_ALL];
byte Anim::seq[LEDS_ALL];
uint16_t Anim::positions[LEDS_ALL];
