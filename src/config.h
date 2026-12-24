// Settings as JSON: the same format in flash and on the settings page.
#pragma once
#include <ArduinoJson.h>
#include "model.h"

enum : uint32_t {
  CHG_ANY = 1,
  CHG_PLACE = 2,     // location: fetch the weather again
  CHG_TICKERS = 4,
  CHG_DISPLAY = 8,
  CHG_TZ = 16,
  CHG_REBOOT = 32,   // host name
  CHG_MODULES = 64,
};

void configDefaults(Settings& s);
void configToJson(const Settings& s, JsonObject o, bool secrets);
uint32_t configFromJson(Settings& s, JsonObjectConst o);  // only the keys that are present; returns CHG_* bits
