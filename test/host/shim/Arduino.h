#pragma once
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <cstdlib>
#ifndef PI
#define PI 3.14159265
#endif

typedef uint8_t byte;

#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef pgm_read_byte_near
#define pgm_read_byte_near(p) (*(p))
#endif
#ifndef F
#define F(x) (x)
#endif

#ifndef min
#define min(a, b) ((a) < (b) ? (a) : (b))
#endif
#ifndef max
#define max(a, b) ((a) > (b) ? (a) : (b))
#endif

struct SerialStub
{
  template <typename T> void print(T) {}
  template <typename T> void println(T) {}
  void println() {}
};
inline SerialStub Serial;
