#pragma once

#include "config.h"

void WebServerSetup(GarlandApp &app);
// Boot path only (engine not running yet): writes the custom palette storage directly.
void loadCustomPal(GarlandApp &app, int pId);
// Reads custom palette pId from pallete.json into out (up to capacity colors).
// Returns the color count; 0 when the file/palette is missing or broken (B16).
int readCustomPal(int pId, Color *out, int capacity);
