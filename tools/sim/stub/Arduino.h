// Just enough of Arduino for src/ui.cpp in the simulator. See sim_device.cpp.
#pragma once
#include <algorithm>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
using std::max;
using std::min;
#define LOW  0
#define HIGH 1
uint32_t millis();
void delay(uint32_t ms);
void digitalWrite(int pin, int v);
struct String {
  const char* s;
  const char* c_str() const { return s; }
  String toString() const { return *this; }
};
