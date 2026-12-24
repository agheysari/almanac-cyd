#include "light.h"
#include <Arduino.h>

#define PIN_LIGHT 34

static float sMv = -1;

void lightBegin() {
  pinMode(PIN_LIGHT, INPUT);
  analogSetPinAttenuation(PIN_LIGHT, ADC_11db);  // up to 2.4 V: in the dark it reaches about half of 3.3 V
}

// The screen's own light flickers at 5 kHz, so a reading is the mean of several
// spread over more than one of its periods.
void lightLoop() {
  static uint32_t last = 0;
  if (sMv >= 0 && millis() - last < 100) return;
  last = millis();
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(PIN_LIGHT);
  float v = sum / 16.0f;
  sMv = sMv < 0 ? v : sMv + (v - sMv) * 0.1f;  // settles in about a second
}

int lightMv() { return (int)lroundf(sMv); }
