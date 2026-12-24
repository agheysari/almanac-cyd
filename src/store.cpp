// Settings in flash: one JSON text in NVS.
#include "app.h"
#include <Preferences.h>

Settings gCfg;

static bool readJson(const char* space, JsonDocument& doc) {
  Preferences p;
  if (!p.begin(space, true)) return false;
  String js = p.getString("cfg", "");
  p.end();
  return js.length() && !deserializeJson(doc, js);
}

// On a board that ran SkyRadar, start with its location, time zone and screen
// adjustments. SkyRadar's own settings stay as they are.
static void adoptSkyRadar() {
  JsonDocument old, take;
  if (!readJson("skyradar", old)) return;
  for (const char* k : {"lat", "lon", "locName", "tz", "tzName", "brightness", "colorStrength", "warmth", "flip", "invert",
                        "calX0", "calX1", "calY0", "calY1"})
    if (!old[k].isNull()) take[k] = old[k];
  take["tempF"] = (old["tempUnit"] | 0) == 1;
  // its default is London Heathrow: that means nobody chose a place
  float lat = old["lat"] | 51.47f, lon = old["lon"] | -0.4543f;
  take["locSet"] = fabsf(lat - 51.47f) > 0.0005f || fabsf(lon + 0.4543f) > 0.0005f;
  configFromJson(gCfg, take.as<JsonObjectConst>());
}

void storeLoad() {
  configDefaults(gCfg);
  JsonDocument doc;
  if (readJson("almanac", doc)) configFromJson(gCfg, doc.as<JsonObjectConst>());
  else {
    adoptSkyRadar();
    storeSave();
  }
}

bool storeSave() {
  JsonDocument doc;
  configToJson(gCfg, doc.to<JsonObject>(), true);
  String js;
  serializeJson(doc, js);
  Preferences p;
  if (!p.begin("almanac", false)) return false;
  bool ok = p.putString("cfg", js) == js.length();
  p.end();
  return ok;
}

void storeFactory() {
  Settings d;
  configDefaults(d);
  d.calX0 = gCfg.calX0; d.calX1 = gCfg.calX1; d.calY0 = gCfg.calY0; d.calY1 = gCfg.calY1;
  d.invert = gCfg.invert;
  d.flip = gCfg.flip;
  lockData();
  gCfg = d;
  unlockData();
  storeSave();
}
