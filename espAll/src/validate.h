#ifndef validate_h
#define validate_h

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

#endif
