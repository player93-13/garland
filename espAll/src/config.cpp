#include <LittleFS.h>
#include <ArduinoJson.h>
#include "config.h"
#include "anim.h"
#include "web.h"
#include "validate.h"
#define LastStateFileName "/lastState.json"

LastState State = LastState();

// калибровка елки
TreeRound rounds[256];
uint16_t rounds_count;

void LoadConfig()
{
  File _f = LittleFS.open(LastStateFileName, FILE_READ);
  JsonDocument _doc;
  DeserializationError _error = deserializeJson(_doc, _f);
  if (_error) {
#ifdef DEBUG
    Serial.print(F("deserializeJson() failed: "));
    Serial.println(_error.c_str());
#endif
    _f.close();
    return;
  }
  State.animId = _doc["animId"] | 101;
  State.palId = _doc["palId"] | 0;
  _f.close();

  if (State.palId > 100)
  {
    loadCustomPal(State.palId);
    // B19: keep raw custom id in State; AnimSetup resolves it to PALCUSTOM_ID.
  }
}

void SaveConfig()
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
  _doc["animId"] = State.animId;
  _doc["palId"] = State.palId;

  if (serializeJson(_doc, _f) == 0) {
#ifdef DEBUG
    Serial.println(F("Failed to write to file"));
#endif
  }
  _f.close();
}

void SaveCalibration(uint8_t *data, size_t len)
{
  LittleFS.remove(CalibrationFileName);
  File _f = LittleFS.open(CalibrationFileName, FILE_WRITE);
  _f.write(data, len);
  _f.close();
}

void LoadCalibration()
{
  File _f = LittleFS.open(CalibrationFileName, FILE_READ);
  JsonDocument _doc;
  DeserializationError _error = deserializeJson(_doc, _f);
  if (_error) {
#ifdef DEBUG
    Serial.print(F("deserializeJson() failed: "));
    Serial.println(_error.c_str());
#endif
    rounds_count = 0;
    _f.close();
    return;
  }

  rounds_count = clampRoundsCount(_doc.size());
  for (int i = 0; i < rounds_count; i++)
  {
    rounds[i].r_width = _doc[i]["r_width"];
    rounds[i].r_azimuth = _doc[i]["r_azimuth"];
    rounds[i].r_ypos = _doc[i]["r_ypos"];
  }
  _f.close();
}