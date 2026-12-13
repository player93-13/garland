#pragma once
// Minimal host shim for the two FastLED symbols effects use under test.
// sin8 must be deterministic; visual fidelity is irrelevant on the host.
#include <cmath>
#include <cstdint>

inline uint8_t sin8(uint32_t x)
{
  double v = std::sin((double)(x & 255) * 3.14159265358979323846 / 128.0);
  int r = (int)std::lround(127.5 + 127.5 * v);
  if (r < 0)
    r = 0;
  if (r > 255)
    r = 255;
  return (uint8_t)r;
}
