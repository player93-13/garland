#pragma once
#include <cstdint>

// Deterministic xorshift32 generator (E2). Effects use Context::rng instead of
// global random()/rng()/rngb(), so host tests can seed and replay frames.
class Rng
{
public:
  Rng(); // system-seeded (esp_random()/clock on ESP32, clock on host)
  explicit Rng(uint32_t seed); // explicit seed for host tests; 0 -> fixed constant

  uint32_t next();
  uint8_t nextByte();
  float nextFloat01(); // [0,1)
  // Arduino random() semantics: [min, max); max<=min returns min.
  int nextInt(int min, int max);
  int nextInt(int max) { return nextInt(0, max); }

private:
  uint32_t state_;
};
