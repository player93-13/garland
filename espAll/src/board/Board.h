#pragma once

// Board-specific pins, geometry and FastLED segments.
// Values are taken 1:1 from the former macros in anim.h (GARL-3 / E1 freeze).

namespace board
{

#if CONFIG_IDF_TARGET_ESP32
constexpr int kPinOrange1 = 32; // garl 1
constexpr int kPinBlue1 = 25;   // garl 2
constexpr int kPinGreen1 = 17;  // garl 3
constexpr int kPinBrown1 = 16;  // star
constexpr int kPinOrange2 = 18; // wall
constexpr int kPinBlue2 = 26;
constexpr int kPinGreen2 = 33;
constexpr int kPinBrown2 = 34;
constexpr int kPinPsOn = 22; // power switch
#elif CONFIG_IDF_TARGET_ESP32S2
constexpr int kPinOrange1 = 4;  // garl 1
constexpr int kPinBlue1 = 2;    // garl 2
constexpr int kPinGreen1 = 8;   // garl 3
constexpr int kPinBrown1 = 10;  // star
constexpr int kPinOrange2 = 36; // wall
constexpr int kPinBlue2 = 38;
constexpr int kPinGreen2 = 21;
constexpr int kPinBrown2 = 17;
constexpr int kPinPsOn = 14; // power switch
#else
#error "board/Board.h: unsupported target. Expected CONFIG_IDF_TARGET_ESP32 or CONFIG_IDF_TARGET_ESP32S2; add the board pins/geometry here instead of guessing defaults."
#endif

// Geometry (same for both boards, as before).
constexpr int kGarl1 = 400;
constexpr int kGarl2 = 200;
constexpr int kGarl3 = 300;
constexpr int kGarl = kGarl1 + kGarl2 + kGarl3;
constexpr int kStar = 11;
constexpr int kWallWidth = 16;
constexpr int kWallHeight = 25;
constexpr int kVideoWidth = 16;
constexpr int kVideoHeight = 28;
constexpr int kWall = kWallWidth * kWallHeight + 1;
constexpr int kWallOffset = kGarl + kStar + 1;
constexpr int kLedsAll = kGarl + kStar + kWall; // number of LEDs in the strip

// FastLED segments in registration order, as in the former AnimSetup():
// wall first, then garland segments 1..3 (the third includes the star).
struct LedSegment
{
  int pin;
  int offset;
  int count;
};

constexpr LedSegment kLedSegments[] = {
    {kPinOrange2, kGarl + kStar, kWall},
    {kPinOrange1, 0, kGarl1},
    {kPinBlue1, kGarl1, kGarl2},
    {kPinGreen1, kGarl1 + kGarl2, kGarl3 + kStar},
};
constexpr int kLedSegmentCount = 4;

static_assert(kLedSegments[0].count + kLedSegments[1].count +
                  kLedSegments[2].count + kLedSegments[3].count ==
              kLedsAll,
              "board LED segments must cover the whole frame");

} // namespace board
