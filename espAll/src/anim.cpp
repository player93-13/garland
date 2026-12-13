#include <FastLED.h>
#include "color.h"
#include "palette.h"
#include "anim.h"
#include "config.h"
#include "validate.h"

extern LastState State;

Color PalCustom_ [64];
Palette PalCustom = { 1, PalCustom_ };

Color *leds;
CRGB leds_FastLed[LEDS_ALL];

//video
uint8_t wallBytes[VIDEO_WIDTH * VIDEO_HEIGHT * sizeof(Color)];
Color (*matrix)[VIDEO_WIDTH][VIDEO_HEIGHT] = (Color (*)[VIDEO_WIDTH][VIDEO_HEIGHT]) wallBytes;
bool wallBytesReady = false;
bool runWallVideo = false;

uint16_t frames = 0;
unsigned long secTime;

Palette * pals[PALS] = {&PalRgb, &PalRainbow, &PalRainbowStripe, &PalParty, &PalHeat, &PalFire, &PalIceBlue, &PalCustom};

Anim::Anim()
{
  nextms = millis();
}

void Anim::setPeriod(byte period) {
  this->period = period;
}

void Anim::setPalette(Palette * pal) {
  this->palette = pal;
  if (setUpOnPalChange) {
    setUp();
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
  if ((int32_t)(uint32_t)(now - nextms) < 0 || off || (runWallVideo && !wallBytesReady)) {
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

  if (runImpl != NULL)
  {
    (this->*runImpl)();
  }

  if (runWallVideo) {
    wallBytesReady = false;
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

void Anim::setUp()
{
  transms = millis() + TRANSITION_MS;

  //switch operation buffers (for transition to operate)
  if (leds == leds1) {
    leds = leds2;
  } else {
    leds = leds1;
  }

  if (setUpImpl != NULL) {
    (this->*setUpImpl)();
  }
}

void Anim::doSetUp()
{
  if (!setUpOnPalChange) {
    setUp();
  }
}

void Anim::setAnim(byte animInd)
{
  off = false;
  runWallVideo = false;

  switch (animInd) {
    case 0:
      setUpImpl = &Anim::animRun_SetUp;
      runImpl = &Anim::animRun_Run;
      setUpOnPalChange = true;
      break;
    case 1:
      setUpImpl = &Anim::animPixieDust_SetUp;
      runImpl = &Anim::animPixieDust_Run;
      setUpOnPalChange = true;
      break;
    case 2:
      setUpImpl = &Anim::animPixieDustGrad_SetUp;
      runImpl = &Anim::animPixieDustGrad_Run;
      setUpOnPalChange = true;
      break;
    case 3:
      setUpImpl = &Anim::animSparkr_SetUp;
      runImpl = &Anim::animSparkr_Run;
      setUpOnPalChange = true;
      break;
    case 4:
      setUpImpl = &Anim::animSparkrGrad_SetUp;
      runImpl = &Anim::animSparkrGrad_Run;
      setUpOnPalChange = true;
      break;
    case 5:
      setUpImpl = &Anim::animRandCyc_SetUp;
      runImpl = &Anim::animRandCyc_Run;
      setUpOnPalChange = true;
      break;
    case 6:
      setUpImpl = &Anim::animRandCycGlow_SetUp;
      runImpl = &Anim::animRandCycGlow_Run;
      setUpOnPalChange = true;
      break;
    case 7:
      setUpImpl = &Anim::animStars_SetUp;
      runImpl = &Anim::animStars_Run;
      setUpOnPalChange = true;
      break;
    case 8:
      setUpImpl = &Anim::animSpread_SetUp;
      runImpl = &Anim::animSpread_Run;
      setUpOnPalChange = true;
      break;
    case 9:
      setUpImpl = &Anim::animAurora_SetUp;
      runImpl = &Anim::animAurora_Run;
      setUpOnPalChange = true;
      break;
    case 10:
      setUpImpl = &Anim::animWarmHug_SetUp;
      runImpl = &Anim::animWarmHug_Run;
      setUpOnPalChange = true;
      break;
    case 11:
      setUpImpl = &Anim::animFallingSnow_SetUp;
      runImpl = &Anim::animFallingSnow_Run;
      setUpOnPalChange = true;
      break;
    case 12:
      setUpImpl = &Anim::animHeartbeat_SetUp;
      runImpl = &Anim::animHeartbeat_Run;
      setUpOnPalChange = true;
      break;
    case ANIM_FILL_ID:
      setUpImpl = &Anim::animFill_SetUp;
      runImpl = &Anim::animFill_Run;
      setUpOnPalChange = true;
      break;
    case ANIM_VIDEO_ID:
      setUpImpl = &Anim::animVideo_SetUp;
      runImpl = &Anim::animVideo_Run;
      setUpOnPalChange = true;
      runWallVideo = true;
      break;
    case ANIM_CALIBRATE_ID:
      setUpImpl = &Anim::animCalibrate_SetUp;
      runImpl = &Anim::animCalibrate_Run;
      setUpOnPalChange = true;
      break;
    default:
      setUpImpl = &Anim::animOff_SetUp;
      runImpl = &Anim::animOff_Run;
      setUpOnPalChange = true;
      break;
  }
}

Color Anim::getMatrix(int i, int j)
{
  if (!validRow(i, VIDEO_WIDTH) || !validRow(j, VIDEO_HEIGHT))
    return Color(0);
  return (*matrix)[i][j];
}

void Anim::setMatrix(Color c, int i, int j)
{
  if (!validRow(i, VIDEO_WIDTH) || !validRow(j, VIDEO_HEIGHT))
    return;
  (*matrix)[i][j] = c;
}

unsigned int rng() {
  static unsigned int y = 0;
  y += micros(); // seeded with changing number
  y ^= y << 2; y ^= y >> 7; y ^= y << 7;
  return (y);
}

byte rngb() {
  return (byte)rng();
}

void fxInitPositions(uint16_t *positions)
{
    for (int i=0; i<LEDS_ALL; i++) {
        positions[i] = i;
    }
}

void fxShufflePositions(uint16_t *positions)
{
    for (int i=0; i<LEDS_ALL; i++) {
        uint16_t ind = (uint16_t)(rngb() * LEDS_ALL / 256);
        if (ind != i) {
            uint16_t tmp = positions[ind];
            positions[ind] = positions[i];
            positions[i] = tmp;
        }
    }
}

void applySparkleBand(Color *leds, int phase, int dustLength, Color sparkle)
{
    for (int k = phase - dustLength / 2; k < (phase + dustLength / 2); k++)
    {
        if (k >= 0 && k < LEDS_ALL)
        {
            int mix = abs(k - phase) * 255 / dustLength + random(-100, 100);
            if (mix < 0)
            {
                mix = 0;
            }
            else if (mix > 255)
            {
                mix = 255;
            }
            leds[k] = sparkle.interpolate(leds[k], mix);
        }
    }
}

Color Anim::GetGradientColor(int pos, uint8_t colorOffset, int paletteCut)
{
  paletteCut = clampPaletteCut(paletteCut); // B7
  uint8_t x = ((256 * pos / LEDS_ALL / paletteCut) + colorOffset) % 256;

  return palette->getPalColor(x);
}

Anim anim = Anim();

void AnimSetup()
{
  FastLED.addLeds<APA106, board::kPinOrange2, GRB>(leds_FastLed, board::kLedSegments[0].offset, board::kLedSegments[0].count);
  FastLED.addLeds<APA106, board::kPinOrange1, GRB>(leds_FastLed, board::kLedSegments[1].offset, board::kLedSegments[1].count);
  FastLED.addLeds<APA106, board::kPinBlue1, GRB>(leds_FastLed, board::kLedSegments[2].offset, board::kLedSegments[2].count);
  FastLED.addLeds<APA106, board::kPinGreen1, GRB>(leds_FastLed, board::kLedSegments[3].offset, board::kLedSegments[3].count);

  //FastLED.addLeds<APA106, PIN_BROWN_1>(leds_FastLed, GARL, STAR);
  
  LoadConfig();
  static const int kKnownAnimIds[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 98, 99, 100, 101};
  anim.setAnim(clampAnimId(State.animId, kKnownAnimIds, 17, 101));
  anim.setPaletteById(resolvePaletteIndex(State.palId, PALS, PALCUSTOM_ID));
  anim.setPeriod(20);
  anim.doSetUp();
}

Color Anim::leds1[LEDS_ALL];
Color Anim::leds2[LEDS_ALL];
Color Anim::ledstmp[LEDS_ALL];
byte Anim::seq[LEDS_ALL];
uint16_t Anim::positions[LEDS_ALL];
