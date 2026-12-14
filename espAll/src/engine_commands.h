#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include "color.h"
#include "config.h"
#include "validate.h"

// Engine command mailbox (race fix after E3).
//
// The web layer (AsyncTCP/AsyncUDP tasks) must never touch engine state
// directly: setAnim/setPalette run effect setup, swap frame buffers and
// rewrite shared scratch buffers, while loop() may be rendering on the other
// core (or be preempted mid-frame on single-core ESP32-S2). Example of the
// former failure: Snow keeps 1/16-px fixed point in scratch.positions
// (up to 16*N); a switch to Sparkr published the new EffectDef before its
// setup re-initialised positions, so a concurrent Sparkr run indexed
// leds[] far out of bounds.
//
// Writers (web tasks) post into one pending slot under a mutex; the engine
// thread (loop) consumes the slot at the start of a frame and applies it. Posts
// merge "latest wins" per field group, so an effect switch posted after a
// calibration upload keeps the uploaded rounds.
struct EngineCommand
{
  bool hasEffect = false;
  int animId = 101;
  int palIndex = 0;       // pals[] index (custom ids already mapped to kPalCustomId); clamped by setPaletteById
  bool setPalette = true; // false: only the effect changes (calibrate keeps palette)
  float speed = kSpeedDefault;

  bool hasCustomPalette = false;
  uint8_t customCount = 0;
  Color customColors[kCustomPaletteCapacity];

  bool hasRounds = false;
  uint16_t roundsCount = 0;
  TreeRound rounds[kRoundsCapacity];

  bool empty() const { return !hasEffect && !hasCustomPalette && !hasRounds; }
  void clear()
  {
    hasEffect = false;
    hasCustomPalette = false;
    hasRounds = false;
  }
};

class EngineMailbox
{
public:
  // --- writer side (any task) ---
  void postEffect(int animId, int palIndex, float speed, bool setPalette = true)
  {
    std::lock_guard<std::mutex> lock(mutex_);
    pending_.hasEffect = true;
    pending_.animId = animId;
    pending_.palIndex = palIndex;
    pending_.speed = speed;
    pending_.setPalette = setPalette;
  }

  void postCustomPalette(const Color *colors, int count)
  {
    int n = clampCustomColorCount(count, kCustomPaletteCapacity);
    std::lock_guard<std::mutex> lock(mutex_);
    pending_.hasCustomPalette = true;
    pending_.customCount = (uint8_t)n;
    for (int i = 0; i < n; i++)
      pending_.customColors[i] = colors[i];
  }

  void postRounds(const TreeRound *rounds, uint16_t count)
  {
    uint16_t n = count > kRoundsCapacity ? (uint16_t)kRoundsCapacity : count;
    std::lock_guard<std::mutex> lock(mutex_);
    pending_.hasRounds = true;
    pending_.roundsCount = n;
    std::memcpy(pending_.rounds, rounds, sizeof(TreeRound) * n);
  }

  // --- reader side (engine thread only) ---
  // Hands the pending command to fn under the lock, then clears the slot.
  // fn must only copy data out (palette colors, rounds, effect fields): no
  // I/O and no calls back into the mailbox. The engine applies the effect
  // switch after consume() returns, outside the lock. Returns false when
  // nothing was pending (fn not called). No second 1.7 KB command buffer.
  template <typename Fn>
  bool consume(Fn &&fn)
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (pending_.empty())
      return false;
    fn(static_cast<const EngineCommand &>(pending_));
    pending_.clear();
    return true;
  }

private:
  std::mutex mutex_;
  EngineCommand pending_;
};
