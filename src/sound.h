// Alarm and timer sounds on the CYD's speaker connector (GPIO26, on-board amplifier).
#pragma once
#include <stdint.h>

enum Tune : uint8_t { TUNE_OFF = 0, TUNE_ALARM, TUNE_TIMER, TUNE_TEST, TUNE_HOUR, TUNE_PRICE };
void soundBegin();
void soundPlay(uint8_t tune);  // the alarm and timer repeat until TUNE_OFF
