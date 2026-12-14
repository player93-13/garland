#pragma once
#include <atomic>
#include <cstring>
#include "palette.h"
#include "rng.h"
#include "validate.h"
#include "board/Board.h"

// Transitional aliases mapping the former macros to board constants (E1 freeze).
#define PIN_ORANGE_1 board::kPinOrange1
#define PIN_BLUE_1 board::kPinBlue1
#define PIN_GREEN_1 board::kPinGreen1
#define PIN_BROWN_1 board::kPinBrown1
#define PIN_ORANGE_2 board::kPinOrange2
#define PIN_BLUE_2 board::kPinBlue2
#define PIN_GREEN_2 board::kPinGreen2
#define PIN_BROWN_2 board::kPinBrown2
#define PIN_PS_ON board::kPinPsOn

#define GARL1 board::kGarl1
#define GARL2 board::kGarl2
#define GARL3 board::kGarl3
#define GARL board::kGarl
#define STAR board::kStar
#define WALL_WIDTH board::kWallWidth
#define WALL_HEIGHT board::kWallHeight
#define VIDEO_WIDTH board::kVideoWidth
#define VIDEO_HEIGHT board::kVideoHeight
#define WALL board::kWall
#define WALL_OFFSET board::kWallOffset
#define LEDS_ALL board::kLedsAll // number of LEDs in the strip.

#define PALS 8   // number of palettes
#define PALCUSTOM_ID kPalCustomId // canonical constant lives in validate.h (E3)
#define ANIM_CALIBRATE_ID 98
#define ANIM_VIDEO_ID 99
#define ANIM_FILL_ID 100

#define TRANSITION_MS 500 // transition time between animations, ms

// brigthness animation amplitude shift. true BrA amplitude is calculated as (0..127) value shifted right by this amount
#define BRA_AMP_SHIFT 1
// brigthness animation amplitude offset
#define BRA_OFFSET (255 - 80)

// probability of spark when in idle plase
#define SPARK_PROB 3

// ---- E2 types (docs/REFACTORING_PLAN.md §8.2) ----

// Video wall frame. Replaces the old cast pointer over wallBytes.
// px[x][y], x in [0,VIDEO_WIDTH), y in [0,VIDEO_HEIGHT).
struct VideoFrame
{
  Color px[VIDEO_WIDTH][VIDEO_HEIGHT];

  void clear()
  {
    for (int i = 0; i < VIDEO_WIDTH; i++)
      for (int j = 0; j < VIDEO_HEIGHT; j++)
        px[i][j] = Color(0);
  }
  Color at(int x, int y) const // black when out of bounds
  {
    if (!validRow(x, VIDEO_WIDTH) || !validRow(y, VIDEO_HEIGHT))
      return Color(0);
    return px[x][y];
  }
  void set(int x, int y, Color c) // no-op when out of bounds
  {
    if (!validRow(x, VIDEO_WIDTH) || !validRow(y, VIDEO_HEIGHT))
      return;
    px[x][y] = c;
  }
};

// Double-buffered video frame exchange (E3, B1 race fix).
// Owner: the engine (Anim member in anim.cpp). Writer: the AsyncUDP packet
// callback task; reader: loop() via the engine, which pins readableMutable()
// into Context::video once per frame.
// std::atomic<int/bool> rather than volatile: on ESP32 these are lock-free
// single-word atomics, and the release-store in publish() (after the memcpy
// into the inactive buffer) orders the frame bytes before the index flip,
// while the acquire-load in readable() orders the reader after it. volatile
// would provide neither ordering. The writer only ever touches writable()
// (the inactive buffer), so the readable frame is never torn mid-read; the
// residual window is a publish landing during one pinned frame, after which
// the pinned pointer still refers to the previous (now inactive) buffer --
// accepted for this two-buffer scheme (packet period >> frame render).
struct VideoFrameExchange
{
  VideoFrame frames[2];
  std::atomic<int> activeIndex{0};
  std::atomic<bool> frameReady{false};

  VideoFrameExchange()
  {
    frames[0].clear();
    frames[1].clear();
  }

  int active() const { return activeIndex.load(std::memory_order_acquire) & 1; }
  const VideoFrame &readable() const { return frames[active()]; }
  VideoFrame &readableMutable() { return frames[active()]; } // loop/engine side only
  VideoFrame &writable() { return frames[1 - active()]; }    // UDP writer side only

  void publish()
  {
    activeIndex.store(1 - active(), std::memory_order_release);
    frameReady.store(true, std::memory_order_release);
  }

  // UDP receive path: oversize packets are dropped whole (udpPacketOk, B1);
  // a short packet copies its bytes into the inactive frame, as the former
  // single-buffer memcpy did. Returns false when dropped.
  bool receive(const uint8_t *data, size_t len)
  {
    if (data == nullptr || !udpPacketOk(len, sizeof(VideoFrame)))
      return false;
    if (len > 0)
      std::memcpy(writable().px, data, len);
    publish();
    return true;
  }

  bool ready() const { return frameReady.load(std::memory_order_acquire); }
  void clearReady() { frameReady.store(false, std::memory_order_release); }
};

// Snow fall speed at the reference length (owner decision, E2 review):
// 10 px/s before the N/300 length scaling. Pinned by a behavioral host test.
inline constexpr float kSnowFallPxPerSec = 10.0f;

// Brightness "glow" animation (BrA), formerly Anim::bra* fields/methods.
// Phase is in units/second (§8.6); spatial frequency stays per pixel as before.
struct Glow
{
  float phase = 0.0f;       // 0..256, advanced by phasePerSec
  float phasePerSec = 250.0f; // former braPhaseSpd 3..7 per 20 ms frame -> 150..350/s
  int freq = 80;            // former braFreq, per pixel (40..119)
};

struct EffectParams
{
  float speed = 1.0f; // multiplier, 0.25..4 (clamped by callers/validation later)
};

// Scalar state of the single active effect instance. No arrays here:
// seq/positions/ledstmp stay scratch buffers owned by the engine (§8.2 BSS budget).
// Field reuse per effect is documented at each setup():
//   posF   - continuous sweep position in pixels (or palette units for Run)
//   phaseF - continuous palette phase for Aurora/WarmHug/Heartbeat
//   pos    - effect-specific int (Heartbeat center, Snow flake count)
//   phase  - effect-specific int
//   inc    - effect-specific int speed/interval kept from the former code
//   auxF   - one derived float (step per pixel / px-per-sec velocity)
//   acc    - fixed-step accumulator (fractional steps carried across frames)
//   spawnAcc - spawn-rate accumulator (events/second * dt)
//   timer  - seconds since setup / last toggle
struct FxState
{
  float posF = 0.0f;
  float phaseF = 0.0f;
  int32_t pos = 0;
  int32_t phase = 0;
  int32_t inc = 0;
  int32_t palCut = 1;
  float auxF = 0.0f;
  float acc = 0.0f;
  float spawnAcc = 0.0f;
  float timer = 0.0f;
  Color curColor{};
  Color prevColor{};
  uint8_t curOff = 127;
  uint8_t prevOff = 0;
  float startSec = 0.0f;
};

struct Context; // below

struct EffectDef
{
  int id;
  const char *name;
  uint16_t periodMs; // engine frame cadence, NOT effect speed (§8.2)
  bool isVideoWall;
  void (*setup)(struct EffectInstance &, Context &);
  void (*run)(struct EffectInstance &, Context &);
};

struct EffectInstance
{
  const EffectDef *def = nullptr;
  EffectParams params;
  FxState st;
};

// Scratch buffers owned by the engine (or by host tests). Effects must not
// allocate their own per-effect arrays (BSS budget, §8.2).
struct Scratch
{
  uint8_t *seq = nullptr;
  uint16_t *positions = nullptr;
  Color *ledstmp = nullptr;
};

struct Context
{
  float nowSec = 0.0f;
  float dtSec = 0.02f;
  float speed = 1.0f; // copy of active instance params.speed, kept in sync by engine
  int n = LEDS_ALL;
  Color *leds = nullptr;
  Palette *palette = nullptr;
  Rng *rng = nullptr;
  VideoFrame *video = nullptr;
  Scratch scratch;
  Glow glow;
  bool *powerOff = nullptr; // Off effect signals the engine through FxState+this
};

// Glow free functions (animGlow.cpp). glowAdvance must be called once per frame.
void glowSetup(Glow &glow, Rng &rng);
void glowLed(Glow &glow, Color &color, int i);
void glowApplyLed(Glow &glow, Color *leds, int i); // glowLed on leds[i]
void glowAdvance(Glow &glow, const Context &ctx);

// Registry + factory (effects_registry.cpp; no FastLED/engine dependency).
const EffectDef *findEffect(int id); // unknown id -> Off def
EffectInstance *createEffect(int id, const EffectParams &params = EffectParams());
int effectCount();
const EffectDef *offEffectDef();

// Shared free helpers for effects (fx_helpers.cpp).
void fxInitPositions(uint16_t *positions, int n);
void fxShufflePositions(uint16_t *positions, int n, Rng &rng);
void applySparkleBand(Color *leds, int n, int phase, int dustLength, Color sparkle, Rng &rng);
Color fxGradientColor(Palette *palette, int pos, uint8_t colorOffset, int paletteCut, int n);

// Effect setup/run entry points (one pair per registered effect).
void fxOffSetup(EffectInstance &inst, Context &ctx);
void fxOffRun(EffectInstance &inst, Context &ctx);
void fxFillSetup(EffectInstance &inst, Context &ctx);
void fxFillRun(EffectInstance &inst, Context &ctx);
void fxRunSetup(EffectInstance &inst, Context &ctx);
void fxRunRun(EffectInstance &inst, Context &ctx);
void fxRandCycSetup(EffectInstance &inst, Context &ctx);
void fxRandCycRun(EffectInstance &inst, Context &ctx);
void fxRandCycGlowSetup(EffectInstance &inst, Context &ctx);
void fxRandCycGlowRun(EffectInstance &inst, Context &ctx);
void fxStarsSetup(EffectInstance &inst, Context &ctx);
void fxStarsRun(EffectInstance &inst, Context &ctx);
void fxPixieDustSetup(EffectInstance &inst, Context &ctx);
void fxPixieDustRun(EffectInstance &inst, Context &ctx);
void fxPixieDustGradSetup(EffectInstance &inst, Context &ctx);
void fxPixieDustGradRun(EffectInstance &inst, Context &ctx);
void fxSparkrSetup(EffectInstance &inst, Context &ctx);
void fxSparkrRun(EffectInstance &inst, Context &ctx);
void fxSparkrGradSetup(EffectInstance &inst, Context &ctx);
void fxSparkrGradRun(EffectInstance &inst, Context &ctx);
void fxSpreadSetup(EffectInstance &inst, Context &ctx);
void fxSpreadRun(EffectInstance &inst, Context &ctx);
void fxAuroraSetup(EffectInstance &inst, Context &ctx);
void fxAuroraRun(EffectInstance &inst, Context &ctx);
void fxWarmHugSetup(EffectInstance &inst, Context &ctx);
void fxWarmHugRun(EffectInstance &inst, Context &ctx);
void fxHeartbeatSetup(EffectInstance &inst, Context &ctx);
void fxHeartbeatRun(EffectInstance &inst, Context &ctx);
void fxSnowSetup(EffectInstance &inst, Context &ctx);
void fxSnowRun(EffectInstance &inst, Context &ctx);
void fxVideoSetup(EffectInstance &inst, Context &ctx);
void fxVideoRun(EffectInstance &inst, Context &ctx);
void fxCalibrateSetup(EffectInstance &inst, Context &ctx);
void fxCalibrateRun(EffectInstance &inst, Context &ctx);

class Anim
{

private:
  // Color arrays - two for making transition
  static Color leds1[LEDS_ALL];
  static Color leds2[LEDS_ALL];
  // auxiliary colors array
  static Color ledstmp[LEDS_ALL];

  // array of Color to work with
  Color *leds;
  Palette *palette = nullptr;

  // millis for next timeslot
  unsigned long nextms;
  // millis to transition end
  unsigned long transms;
  // millis of the previous executed frame (for dtSec)
  unsigned long lastms = 0;

  bool off = false;

  // Set by setAnim(); consumed by the next setPalette()/doSetUp() exactly once.
  bool needsSetup = false;

  static byte seq[LEDS_ALL];
  static uint16_t positions[LEDS_ALL];

  Rng rng;
  EffectInstance *inst = nullptr;
  Context ctx;

  // Video frame double buffer owned by the engine (E3). Accessed from web
  // only through videoExchange() (publish-only receive path), never directly.
  VideoFrameExchange videoExchange_;
  bool runWallVideo = false;

  void performSetup();

public:
  Anim();
  void setPalette(Palette *pal);
  void setPaletteById(int id);
  void setAnim(byte animInd);
  void setAnim(byte animInd, const EffectParams &params); // speed clamped inside
  bool run(); // returns true if actual change has completed, or false if it's dummy call (previous call was too recent in time)
  void doSetUp();

  VideoFrameExchange &videoExchange() { return videoExchange_; }

  // Thin wrappers over the readable video frame (wall access via VideoFrame::at/set).
  Color getMatrix(int i, int j) { return videoExchange_.readable().at(i, j); }
  void setMatrix(Color c, int i, int j) { videoExchange_.readableMutable().set(i, j, c); }

  void showWallFrame()
  {
    int k = WALL_OFFSET;
    for (int i = 0; i < VIDEO_WIDTH; i++)
    {
      if (i % 2 == 0)
      {
        for (int j = 5; j < VIDEO_HEIGHT - 1; j++)
        {
          leds[k++] = videoExchange_.readable().at(i, j);
          if(k > LEDS_ALL - 1) break;
        }
      }
      else
      {
        for (int j = VIDEO_HEIGHT - 1; j >= 0; j--)
        {
          leds[k++] = videoExchange_.readable().at(i, j);
          if(k > LEDS_ALL - 1) break;
        }
      }
    }
  }
};

struct GarlandApp; // config.h (forward only; anim.cpp includes it)
void AnimSetup(GarlandApp &app);
// Applies pending web commands (engine_commands.h); call from loop() before run().
void AnimApplyCommands(GarlandApp &app);
