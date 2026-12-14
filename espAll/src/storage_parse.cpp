#include "storage_parse.h"
#include "validate.h"

bool parseLastState(const JsonDocument &doc, LastState &out)
{
  if (!doc.is<JsonObject>())
    return false;
  LastState parsed;
  parsed.animId = doc["animId"] | 101;
  parsed.palId = doc["palId"] | 0;
  // Backward compatible: files written before E3 have no "speed" -> 1.0.
  parsed.speed = clampSpeed((float)(doc["speed"] | kSpeedDefault));
  out = parsed;
  return true;
}

bool parseLastStateText(const char *data, size_t len, LastState &out)
{
  if (data == nullptr)
    return false;
  JsonDocument doc;
  if (deserializeJson(doc, data, len))
    return false;
  return parseLastState(doc, out);
}

bool parseCalibration(const JsonDocument &doc, TreeRound *rounds, size_t capacity, uint16_t &count)
{
  if (rounds == nullptr || !doc.is<JsonArray>())
    return false;
  uint16_t n = clampRoundsCount(doc.size());
  if ((size_t)n > capacity)
    n = (uint16_t)capacity;
  for (int i = 0; i < n; i++)
  {
    rounds[i].r_width = (uint16_t)(doc[i]["r_width"] | 0);
    rounds[i].r_azimuth = (uint16_t)(doc[i]["r_azimuth"] | 0);
    rounds[i].r_ypos = (uint16_t)(doc[i]["r_ypos"] | 0);
  }
  count = n;
  return true;
}

bool parseCalibrationText(const char *data, size_t len, TreeRound *rounds, size_t capacity, uint16_t &count)
{
  if (data == nullptr)
    return false;
  JsonDocument doc;
  if (deserializeJson(doc, data, len))
    return false;
  return parseCalibration(doc, rounds, capacity, count);
}

void lastStateToDocument(const LastState &state, JsonDocument &doc)
{
  doc.clear();
  doc["animId"] = state.animId;
  doc["palId"] = state.palId;
  doc["speed"] = clampSpeed(state.speed);
}
