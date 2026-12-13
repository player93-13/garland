#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>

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

struct SerialStub
{
  template <typename T> void print(T) {}
  template <typename T> void println(T) {}
  void println() {}
};
inline SerialStub Serial;
