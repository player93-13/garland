#include "rng.h"

#if defined(ESP32) && !defined(CONFIG_IDF_TARGET_ESP32) || defined(ARDUINO_ARCH_ESP32)
#include <esp_random.h>
#define GARL_RNG_SYSTEM_SEED() ((uint32_t)esp_random())
#elif !defined(ESP32)
#include <chrono>
#define GARL_RNG_SYSTEM_SEED() \
  ((uint32_t)std::chrono::steady_clock::now().time_since_epoch().count())
#else
#define GARL_RNG_SYSTEM_SEED() 0x9E3779B9u
#endif

Rng::Rng() : Rng(GARL_RNG_SYSTEM_SEED())
{
}

Rng::Rng(uint32_t seed) : state_(seed != 0 ? seed : 0x9E3779B9u)
{
}

uint32_t Rng::next()
{
  uint32_t y = state_;
  y ^= y << 13;
  y ^= y >> 17;
  y ^= y << 5;
  state_ = y;
  return y;
}

uint8_t Rng::nextByte()
{
  return (uint8_t)(next() >> 24);
}

float Rng::nextFloat01()
{
  return (float)(next() >> 8) * (1.0f / 16777216.0f);
}

int Rng::nextInt(int min, int max)
{
  if (max <= min)
    return min;
  uint32_t range = (uint32_t)(max - min);
  return min + (int)(next() % range);
}
