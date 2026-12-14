#pragma once

#include <cstddef>
#include <cstdint>
#include "color.h"

// B1: UDP packet fits into the frame buffer?
bool udpPacketOk(size_t len, size_t maxLen);

// B3: palette index in [0, paletteCount), otherwise fallback 0.
int clampPaletteIndex(int id, int paletteCount);

// B19: custom palette ids (>100) resolve to customId, others are clamped.
int resolvePaletteIndex(int id, int paletteCount, int customId);

// B3 (anim side, generic): id if present in knownIds, otherwise fallback.
int clampAnimId(int id, const int *knownIds, size_t knownCount, int fallback);

// B5: rounds array capacity is 256.
uint16_t clampRoundsCount(size_t size);

// B6: parse WS payload "C" + 6 hex digits, without writing into data.
bool parseWsColor(const uint8_t *data, size_t len, Color &out);

// B8: row/column index in [0, height).
bool validRow(int y, int height);

// B2: frame index in [0, count), i.e. writing at index stays in the frame.
bool hasCapacity(size_t index, size_t count);

// B7: palette cut must be positive; <= 0 becomes 1.
int clampPaletteCut(int palCut);

// B4: custom palette color count clamped to [0, capacity] (capacity = PalCustom_ size).
int clampCustomColorCount(int count, int capacity);

// E3 shared constants (formerly PALCUSTOM_ID in anim.h / magic 64 in web.cpp).
inline constexpr int kPalCustomId = 7;              // index of PalCustom in pals[]
inline constexpr int kCustomPaletteIdThreshold = 100; // palId > threshold => custom palette id
inline constexpr int kCustomPaletteCapacity = 64;   // PalCustom_ storage capacity
inline constexpr int kRoundsCapacity = 256;         // rounds[] storage capacity (B5)

inline constexpr float kSpeedMin = 0.25f;
inline constexpr float kSpeedMax = 4.0f;
inline constexpr float kSpeedDefault = 1.0f;

// Effect speed multiplier clamped to [kSpeedMin, kSpeedMax]; NaN -> default.
float clampSpeed(float speed);

// B13: reassembles an HTTP request body delivered in chunks
// (ESPAsyncWebServer body handler: index = offset so far, len = chunk,
// total = full body length). Only a complete, in-order body within the
// size limit is accepted; anything else is rejected and the caller must
// drop/reset. Pure byte logic: no Arduino/HTTP dependency (host-tested).
struct CalibrateBodyAssembler
{
  static constexpr size_t kMaxSize = 8192;

  enum class AppendResult
  {
    Incomplete, // accepted, more chunks expected
    Complete,   // accepted, full body assembled
    Rejected    // oversize / out-of-order / inconsistent: drop it
  };

  char buffer[kMaxSize] = {};
  size_t expected = 0;  // total from the first chunk
  size_t received = 0;  // bytes accepted so far
  bool failed = false;

  void reset()
  {
    expected = 0;
    received = 0;
    failed = false;
  }

  bool complete() const { return !failed && expected > 0 && received == expected; }
  size_t length() const { return complete() ? received : 0; }
  const char *text() const { return buffer; }
  const uint8_t *bytes() const { return reinterpret_cast<const uint8_t *>(buffer); }

  AppendResult append(const uint8_t *data, size_t len, size_t index, size_t total);
};
