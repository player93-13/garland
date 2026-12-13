#include <LittleFS.h>
#include <ArduinoJson.h>
#include "config.h"
// NOTE: anim.h intentionally not included (E3): PALCUSTOM_ID now lives in
// validate.h (kPalCustomId); LoadConfig only needs the app wiring.
#include "web.h"
#include "validate.h"
#include "storage_parse.h"
#define LastStateFileName "/lastState.json"

LastState State = LastState();

// калибровка елки
TreeRound rounds[kRoundsCapacity];
uint16_t rounds_count;

void LoadConfig(GarlandApp &app)
{
  File _f = LittleFS.open(LastStateFileName, FILE_READ);
  if (!_f) {
    return;
  }
  String _content = _f.readString();
  _f.close();
  if (!parseLastStateText(_content.c_str(), _content.length(), app.state)) {
#ifdef DEBUG
    Serial.println(F("lastState parse failed, keeping defaults"));
#endif
    return;
  }

  if (app.state.palId > kCustomPaletteIdThreshold)
  {
    loadCustomPal(app, app.state.palId);
    // B19: keep raw custom id in State; AnimSetup resolves it to PALCUSTOM_ID.
  }
}

void SaveConfig(const LastState &state)
{
  LittleFS.remove(LastStateFileName);
  File _f = LittleFS.open(LastStateFileName, FILE_WRITE);
  if (!_f) {
#ifdef DEBUG
    Serial.println(F("Failed to create file"));
#endif
    return;
  }

  JsonDocument _doc;
  lastStateToDocument(state, _doc);

  if (serializeJson(_doc, _f) == 0) {
#ifdef DEBUG
    Serial.println(F("Failed to write to file"));
#endif
  }
  _f.close();
}

void SaveCalibration(const uint8_t *data, size_t len)
{
  LittleFS.remove(CalibrationFileName);
  File _f = LittleFS.open(CalibrationFileName, FILE_WRITE);
  _f.write(data, len);
  _f.close();
}

void LoadCalibration()
{
  File _f = LittleFS.open(CalibrationFileName, FILE_READ);
  if (!_f) {
    rounds_count = 0;
    return;
  }
  String _content = _f.readString();
  _f.close();
  if (!parseCalibrationText(_content.c_str(), _content.length(), rounds, kRoundsCapacity, rounds_count)) {
#ifdef DEBUG
    Serial.println(F("calibration parse failed, no rounds"));
#endif
    rounds_count = 0;
  }
}