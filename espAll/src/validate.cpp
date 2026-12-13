#include "validate.h"

bool udpPacketOk(size_t len, size_t maxLen)
{
  return len <= maxLen;
}

int clampPaletteIndex(int id, int paletteCount)
{
  if (paletteCount <= 0 || id < 0 || id >= paletteCount)
    return 0;
  return id;
}

int resolvePaletteIndex(int id, int paletteCount, int customId)
{
  if (id > kCustomPaletteIdThreshold)
    return clampPaletteIndex(customId, paletteCount);
  return clampPaletteIndex(id, paletteCount);
}

int clampAnimId(int id, const int *knownIds, size_t knownCount, int fallback)
{
  if (knownIds != nullptr)
  {
    for (size_t i = 0; i < knownCount; i++)
    {
      if (knownIds[i] == id)
        return id;
    }
  }
  return fallback;
}

uint16_t clampRoundsCount(size_t size)
{
  return size > (size_t)kRoundsCapacity ? (uint16_t)kRoundsCapacity : (uint16_t)size;
}

namespace
{
int hexVal(uint8_t c)
{
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  return -1;
}
}

bool parseWsColor(const uint8_t *data, size_t len, Color &out)
{
  if (data == nullptr || len < 7 || data[0] != 'C')
    return false;
  int v[6];
  for (int i = 0; i < 6; i++)
  {
    v[i] = hexVal(data[1 + i]);
    if (v[i] < 0)
      return false;
  }
  out = Color((uint8_t)(v[0] * 16 + v[1]),
              (uint8_t)(v[2] * 16 + v[3]),
              (uint8_t)(v[4] * 16 + v[5]));
  return true;
}

bool validRow(int y, int height)
{
  return y >= 0 && y < height;
}

bool hasCapacity(size_t index, size_t count)
{
  return index < count;
}

int clampPaletteCut(int palCut)
{
  return palCut <= 0 ? 1 : palCut;
}

float clampSpeed(float speed)
{
  if (speed != speed) // NaN
    return kSpeedDefault;
  if (speed < kSpeedMin)
    return kSpeedMin;
  if (speed > kSpeedMax)
    return kSpeedMax;
  return speed;
}

CalibrateBodyAssembler::AppendResult CalibrateBodyAssembler::append(const uint8_t *data, size_t len, size_t index, size_t total)
{
  if (failed)
    return AppendResult::Rejected;
  if (data == nullptr && len > 0)
  {
    failed = true;
    return AppendResult::Rejected;
  }
  if (index == 0)
  {
    // First chunk of a body restarts assembly (also recovers after reset).
    expected = total;
    received = 0;
    if (total == 0 || total > kMaxSize)
    {
      failed = true;
      return AppendResult::Rejected;
    }
  }
  else if (total != expected)
  {
    failed = true;
    return AppendResult::Rejected;
  }
  if (index != received || index + len > expected)
  {
    failed = true;
    return AppendResult::Rejected;
  }
  if (len > 0)
  {
    for (size_t i = 0; i < len; i++)
      buffer[index + i] = (char)data[i];
    received += len;
  }
  return complete() ? AppendResult::Complete : AppendResult::Incomplete;
}

int clampCustomColorCount(int count, int capacity)
{
  if (capacity < 0)
    capacity = 0;
  if (count < 0)
    return 0;
  return count > capacity ? capacity : count;
}
