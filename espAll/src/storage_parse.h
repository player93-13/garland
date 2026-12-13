#pragma once
// Pure storage parsers (E3, §8.1: functions, no classes). Kept in their own
// translation unit instead of config.cpp so host tests can link them without
// LittleFS/Anim/web; config.cpp Load*/Save* are thin IO wrappers around them.
//
// Contract: on failure the output is left untouched (callers keep defaults);
// on success the whole output is replaced. Missing fields fall back to the
// defaults of the former inline parsing (animId 101, palId 0, speed 1.0).

#include <cstddef>
#include <cstdint>
#include <ArduinoJson.h>
#include "config.h"

bool parseLastState(const JsonDocument &doc, LastState &out);
bool parseLastStateText(const char *data, size_t len, LastState &out);

bool parseCalibration(const JsonDocument &doc, TreeRound *rounds, size_t capacity, uint16_t &count);
bool parseCalibrationText(const char *data, size_t len, TreeRound *rounds, size_t capacity, uint16_t &count);

// Builds the lastState.json document (speed clamped before writing).
void lastStateToDocument(const LastState &state, JsonDocument &doc);
