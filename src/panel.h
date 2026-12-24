// The display: finds out which chip it has, sends finished strips, backlight.
#pragma once
#include <stddef.h>
#include "gfx.h"

typedef void (*DrawFn)(Canvas& c);

void panelBegin();
void panelApply();                      // rotation and inversion from the settings
void panelBacklight(uint8_t v);
void panelDraw(DrawFn fn);              // calls fn once per strip
void panelCapture(DrawFn fn, void (*out)(const uint8_t* data, size_t len));  // same, as plain RGB565 to out()
const char* panelName();
uint32_t panelFrameUs();                // how long the last panelDraw took, 0 = none yet
