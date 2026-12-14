#pragma once

#include <cstddef>
#include <cstdint>
#include "palette.h"
#include "validate.h"

#define CalibrationFileName "/calibration.json"

class Anim;
struct VideoFrameExchange;
class EngineMailbox;

struct LastState
{
  int animId = 101;
  int palId = 0;
  float speed = 1.0f; // effect speed multiplier, 0.25..4 (validate clampSpeed)
};

//горизонатльное кольцо на елке
struct TreeRound
{
  //количество светодиодов в кольце
  uint16_t r_width;

  //ближайший к окну светодиод (азимут)
  uint16_t r_azimuth;

  //позиция кольца относительно строк на занавесе
  uint16_t r_ypos;
};

// Application wiring passed by reference (composition root in main.cpp).
// The storage itself stays where it was defined (State/rounds in config.cpp,
// PalCustom in anim.cpp, video exchange in Anim); this struct only removes
// the extern-global access from web.cpp. rounds/rounds_count remain extern
// inside anim_calibrate.cpp/anim_video.cpp (documented E3 deviation).
struct GarlandApp
{
  Anim &anim;
  LastState &state;
  Palette &customPalette;
  Color *customColors; // capacity kCustomPaletteCapacity
  TreeRound *rounds;
  uint16_t &roundsCount;
  VideoFrameExchange &video; // publish-only receive path for UDP (web.cpp)
  // Web tasks post engine changes here; loop() applies them (AnimApplyCommands).
  // Web code must not call anim.setAnim/setPalette*, nor write customColors,
  // customPalette or rounds directly once the engine runs.
  EngineMailbox &commands;
};

void LoadConfig(GarlandApp &app);

void SaveConfig(const LastState &state);

void SaveCalibration(const uint8_t *data, size_t len);

void LoadCalibration();
