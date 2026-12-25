#include "config.h"
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void configDefaults(Settings& s) {
  memset(&s, 0, sizeof(s));
  s.lat = 51.4779f;  // Greenwich; not used until a location is set
  s.lon = 0;
  s.h24 = s.seconds = s.timeAll = true;
  s.snoozeMin = 9;
  s.ringMin = 10;
  s.volume = 70;
  const uint16_t P[] = {3, 5, 10, 25};
  memcpy(s.presets, P, sizeof(P));
  static const char* const T[][2] = {{"SPY", ""}, {"QQQ", ""}, {"GC=F", "Gold"}, {"BTC-USD", "Bitcoin"}};
  for (int i = 0; i < 4; i++) {
    strlcpy(s.tickers[i].symbol, T[i][0], sizeof(s.tickers[i].symbol));
    strlcpy(s.tickers[i].name, T[i][1], sizeof(s.tickers[i].name));
  }
  s.homeTickers = 0xFF;
  static const char* const W[][3] = {{"New York", "EST5EDT,M3.2.0,M11.1.0", "America/New_York"},
    {"London", "GMT0BST,M3.5.0/1,M10.5.0", "Europe/London"}, {"Tokyo", "JST-9", "Asia/Tokyo"}};
  for (int i = 0; i < 3; i++) {
    strlcpy(s.clocks[i].name, W[i][0], sizeof(s.clocks[i].name));
    strlcpy(s.clocks[i].tz, W[i][1], sizeof(s.clocks[i].tz));
    strlcpy(s.clocks[i].zone, W[i][2], sizeof(s.clocks[i].zone));
  }
  s.quoteMin = 2;
  s.dateDays = 3;
  s.rainPct = 50;
  s.brightness = 200;
  s.darkBrightness = 40;
  s.colorStrength = s.warmth = 50;
  s.nightDim = s.nightClock = true;
  s.nightFrom = 22;
  s.nightTo = 7;
  s.nightBrightness = 12;
  s.idleMode = IDLE_HOME;
  s.idleSec = 60;
  s.rotateMask = 1 << SC_HOME | 1 << SC_WEATHER | 1 << SC_SKY | 1 << SC_WORLD | 1 << SC_MARKETS;
  s.modules = MOD_ALL;
  const uint8_t C[] = {SC_WEATHER, SC_SKY, SC_MARKETS};
  memcpy(s.cardOrder, C, sizeof(C));
  const uint8_t I[] = {SC_WEATHER, SC_SKY, SC_WORLD, SC_TIMER, SC_STOPWATCH, SC_ALARMS, SC_MARKETS};
  static_assert(sizeof(I) == sizeof(s.iconOrder), "an icon is missing");
  memcpy(s.iconOrder, I, sizeof(I));
  s.led = true;
  s.calX0 = 200; s.calX1 = 3700; s.calY0 = 240; s.calY1 = 3800;
  strlcpy(s.hostname, "almanac", sizeof(s.hostname));
  strlcpy(s.tz, "UTC0", sizeof(s.tz));
  strlcpy(s.tzName, "UTC", sizeof(s.tzName));
}

void configToJson(const Settings& s, JsonObject o, bool secrets) {
  o["lat"] = s.lat; o["lon"] = s.lon;
  o["locSet"] = s.locSet;
  o["locName"] = s.locName;
  o["tempF"] = s.tempF;
  o["windUnit"] = s.windUnit;
  o["h24"] = s.h24; o["seconds"] = s.seconds; o["timeAll"] = s.timeAll;
  JsonArray al = o["alarms"].to<JsonArray>();
  for (const Alarm& a : s.alarms) {
    if (!a.used) continue;
    JsonObject x = al.add<JsonObject>();
    x["h"] = a.hour; x["m"] = a.minute; x["days"] = a.days; x["on"] = a.on; x["label"] = a.label;
  }
  o["snoozeMin"] = s.snoozeMin; o["ringMin"] = s.ringMin; o["volume"] = s.volume;
  o["hourBeep"] = s.hourBeep;
  JsonArray pr = o["presets"].to<JsonArray>();
  for (uint16_t p : s.presets) pr.add(p);
  JsonArray tk = o["tickers"].to<JsonArray>();
  for (int i = 0; i < MAX_TICKERS; i++) {
    const Ticker& t = s.tickers[i];
    if (!t.symbol[0]) continue;
    JsonObject x = tk.add<JsonObject>();
    x["s"] = t.symbol; x["n"] = t.name; x["home"] = s.onHome(i);
    const PriceAlert& a = s.alerts[i];
    if (a.above > 0) x["above"] = a.above;
    if (a.below > 0) x["below"] = a.below;
    if (a.move > 0) x["move"] = a.move;
  }
  JsonArray dt = o["dates"].to<JsonArray>();
  for (const DateNote& n : s.dates) {
    if (!n.name[0]) continue;
    JsonObject x = dt.add<JsonObject>();
    x["d"] = n.year * 10000L + n.month * 100 + n.day; x["r"] = n.repeat; x["n"] = n.name;
  }
  JsonArray wc = o["clocks"].to<JsonArray>();
  for (const WorldClock& w : s.clocks) {
    if (!w.name[0]) continue;
    JsonObject x = wc.add<JsonObject>();
    x["n"] = w.name; x["t"] = w.tz; x["z"] = w.zone;
  }
  o["dateDays"] = s.dateDays;
  o["rainPct"] = s.rainPct;
  o["quoteMin"] = s.quoteMin;
  o["theme"] = s.theme; o["brightness"] = s.brightness;
  o["autoBright"] = s.autoBright; o["darkBrightness"] = s.darkBrightness;
  o["colorStrength"] = s.colorStrength; o["warmth"] = s.warmth;
  o["nightDim"] = s.nightDim; o["nightClock"] = s.nightClock;
  o["nightFrom"] = s.nightFrom; o["nightTo"] = s.nightTo; o["nightBrightness"] = s.nightBrightness;
  o["idleMode"] = s.idleMode; o["idleSec"] = s.idleSec; o["rotateMask"] = s.rotateMask;
  o["modules"] = s.modules; o["modulesKnown"] = MOD_ALL;
  JsonArray co = o["cardOrder"].to<JsonArray>(), io = o["iconOrder"].to<JsonArray>();
  for (uint8_t i : s.cardOrder) co.add(i);
  for (uint8_t i : s.iconOrder) io.add(i);
  o["flip"] = s.flip; o["invert"] = s.invert; o["led"] = s.led;
  o["calX0"] = s.calX0; o["calX1"] = s.calX1; o["calY0"] = s.calY0; o["calY1"] = s.calY1;
  o["hostname"] = s.hostname;
  o["tz"] = s.tz; o["tzName"] = s.tzName;
  if (secrets) o["webPass"] = s.webPass;
  else o["webPassSet"] = s.webPass[0] != 0;
}

// ---- reading: each returns true if the value changed ----

template <typename T>
static bool num(JsonVariantConst v, T& dst, double lo, double hi) {
  if (!v.is<double>()) return false;
  double d = v.as<double>();
  if (isnan(d)) return false;
  T n = (T)(d < lo ? lo : d > hi ? hi : d);
  if (n == dst) return false;
  dst = n;
  return true;
}

static bool flag(JsonVariantConst v, bool& dst) {
  if (!v.is<bool>() || v.as<bool>() == dst) return false;
  dst = v.as<bool>();
  return true;
}

// A new order of what is in dst. What is unknown or there twice is skipped,
// what is missing follows at the end, so nothing can get lost.
static bool order(JsonVariantConst v, uint8_t* dst, int n) {
  if (!v.is<JsonArrayConst>()) return false;
  uint8_t out[SC_COUNT];
  int k = 0;
  auto add = [&](int id) {
    if (memchr(dst, id, n) && !memchr(out, id, k)) out[k++] = id;
  };
  for (JsonVariantConst x : v.as<JsonArrayConst>())
    if (x.is<uint8_t>()) add(x.as<uint8_t>());
  for (int i = 0; i < n; i++) add(dst[i]);
  if (!memcmp(out, dst, n)) return false;
  memcpy(dst, out, n);
  return true;
}

// The tiles on Home: taken as a whole or not at all
static bool tiles(JsonVariantConst v, uint8_t* dst) {
  if (!v.is<JsonArrayConst>() || v.size() != HOME_CARDS) return false;
  uint8_t out[HOME_CARDS];
  uint32_t seen = 0;
  for (int i = 0; i < HOME_CARDS; i++) {
    if (!v[i].is<uint8_t>()) return false;
    const uint8_t id = out[i] = v[i].as<uint8_t>();
    if (!id) continue;
    if (id >= SC_COUNT || !(CARD_KINDS >> id & 1) || seen >> id & 1) return false;
    seen |= 1u << id;
  }
  if (!memcmp(out, dst, sizeof(out))) return false;
  memcpy(dst, out, sizeof(out));
  return true;
}

// Trims, and never cuts a character in half.
static bool str(JsonVariantConst v, char* dst, size_t n) {
  if (!v.is<const char*>()) return false;
  const char* s = v.as<const char*>();
  while (isspace((unsigned char)*s)) s++;
  char b[80];
  strlcpy(b, s, n < sizeof(b) ? n : sizeof(b));
  size_t l = strlen(b);
  if (s[l]) {
    while (l && (s[l] & 0xC0) == 0x80) l--;
    b[l] = 0;
  }
  while (l && isspace((unsigned char)b[l - 1])) b[--l] = 0;
  if (!strcmp(b, dst)) return false;
  strlcpy(dst, b, n);
  return true;
}

uint32_t configFromJson(Settings& s, JsonObjectConst o) {
  uint32_t c = 0;
  auto ch = [&](bool changed, uint32_t bits = 0) { if (changed) c |= CHG_ANY | bits; };
  bool place = num(o["lat"], s.lat, -90, 90);
  place |= num(o["lon"], s.lon, -180, 180);
  place |= flag(o["locSet"], s.locSet);
  ch(place, CHG_PLACE);
  ch(str(o["locName"], s.locName, sizeof(s.locName)));
  ch(flag(o["tempF"], s.tempF));
  ch(num(o["windUnit"], s.windUnit, 0, WU_COUNT - 1));
  ch(flag(o["h24"], s.h24));
  ch(flag(o["seconds"], s.seconds));
  ch(flag(o["timeAll"], s.timeAll));
  if (o["alarms"].is<JsonArrayConst>()) {
    Alarm a[MAX_ALARMS];
    memset(a, 0, sizeof(a));
    int i = 0;
    for (JsonObjectConst x : o["alarms"].as<JsonArrayConst>()) {
      if (i >= MAX_ALARMS) break;
      if (!x["h"].is<int>() || !x["m"].is<int>()) continue;
      Alarm& d = a[i++];
      num(x["h"], d.hour, 0, 23);
      num(x["m"], d.minute, 0, 59);
      num(x["days"], d.days, 0, 127);
      d.on = x["on"] | true;
      d.used = true;
      str(x["label"], d.label, sizeof(d.label));
    }
    bool same = true;
    for (int k = 0; k < MAX_ALARMS; k++) {
      const Alarm &p = a[k], &q = s.alarms[k];
      same &= p.used == q.used && p.hour == q.hour && p.minute == q.minute && p.days == q.days && p.on == q.on && !strcmp(p.label, q.label);
    }
    if (!same) memcpy(s.alarms, a, sizeof(a));
    ch(!same);
  }
  ch(num(o["snoozeMin"], s.snoozeMin, 1, 60));
  ch(num(o["ringMin"], s.ringMin, 1, 60));
  ch(num(o["volume"], s.volume, 0, 100));
  ch(num(o["hourBeep"], s.hourBeep, 0, HB_COUNT - 1));
  for (int i = 0; i < 4; i++) ch(num(o["presets"][i], s.presets[i], 1, 1439));
  if (o["tickers"].is<JsonArrayConst>()) {
    Ticker t[MAX_TICKERS];
    memset(t, 0, sizeof(t));
    PriceAlert al[MAX_TICKERS];
    memset(al, 0, sizeof(al));
    uint8_t home = 0xFF;  // on, unless it says otherwise
    int i = 0;
    for (JsonObjectConst x : o["tickers"].as<JsonArrayConst>()) {
      if (i >= MAX_TICKERS) break;
      const char* p = x["s"] | "";
      size_t l = 0;
      for (; *p && l < sizeof(t[i].symbol) - 1; p++)
        if (isalnum((unsigned char)*p) || strchr(".-^=&", *p)) t[i].symbol[l++] = toupper((unsigned char)*p);
      if (!l) continue;
      str(x["n"], t[i].name, sizeof(t[i].name));
      if (!(x["home"] | true)) home &= ~(1 << i);
      num(x["above"], al[i].above, 0, 1e9);
      num(x["below"], al[i].below, 0, 1e9);
      num(x["move"], al[i].move, 0, 1000);
      i++;
    }
    if (memcmp(t, s.tickers, sizeof(t))) {
      memcpy(s.tickers, t, sizeof(t));
      ch(true, CHG_TICKERS);
    }
    ch(home != s.homeTickers);  // the prices stay
    s.homeTickers = home;
    ch(memcmp(al, s.alerts, sizeof(al)) != 0);
    memcpy(s.alerts, al, sizeof(al));
  }
  if (o["dates"].is<JsonArrayConst>()) {
    DateNote n[MAX_DATES];
    memset(n, 0, sizeof(n));
    int i = 0;
    for (JsonObjectConst x : o["dates"].as<JsonArrayConst>()) {
      if (i >= MAX_DATES) break;
      long d = x["d"] | 0L;
      int y = d / 10000, m = d / 100 % 100;
      if (y < 1900 || y > 2199 || m < 1 || m > 12 || d % 100 < 1 || d % 100 > monthAt(y, m - 1).days) continue;
      if (!str(x["n"], n[i].name, sizeof(n[i].name))) continue;  // no name
      n[i].year = y;
      n[i].month = m;
      n[i].day = d % 100;
      num(x["r"], n[i].repeat, 0, DR_COUNT - 1);
      i++;
    }
    bool same = true;
    for (int k = 0; k < MAX_DATES; k++) {
      const DateNote &p = n[k], &q = s.dates[k];
      same &= p.year == q.year && p.month == q.month && p.day == q.day && p.repeat == q.repeat && !strcmp(p.name, q.name);
    }
    if (!same) memcpy(s.dates, n, sizeof(n));
    ch(!same);
  }
  if (o["clocks"].is<JsonArrayConst>()) {
    WorldClock w[MAX_CLOCKS];
    memset(w, 0, sizeof(w));
    int i = 0;
    for (JsonObjectConst x : o["clocks"].as<JsonArrayConst>()) {
      if (i >= MAX_CLOCKS) break;
      WorldClock n;
      memset(&n, 0, sizeof(n));
      int32_t off;
      // a rule that was cut off or makes no sense would show a wrong time
      if (!str(x["n"], n.name, sizeof(n.name)) || strlen(x["t"] | "") >= sizeof(n.tz) || !str(x["t"], n.tz, sizeof(n.tz)) || !tzOffset(n.tz, 0, &off)) continue;
      str(x["z"], n.zone, sizeof(n.zone));
      w[i++] = n;
    }
    ch(memcmp(w, s.clocks, sizeof(w)) != 0);
    memcpy(s.clocks, w, sizeof(w));
  }
  ch(num(o["dateDays"], s.dateDays, -1, 30));
  ch(num(o["rainPct"], s.rainPct, 0, 100));
  ch(num(o["quoteMin"], s.quoteMin, 1, 60));
  ch(num(o["theme"], s.theme, 0, 5));
  ch(num(o["brightness"], s.brightness, 5, 255), CHG_DISPLAY);
  ch(flag(o["autoBright"], s.autoBright));
  ch(num(o["darkBrightness"], s.darkBrightness, 5, 255));
  ch(num(o["colorStrength"], s.colorStrength, 0, 100));
  ch(num(o["warmth"], s.warmth, 0, 100));
  ch(flag(o["nightDim"], s.nightDim));
  ch(flag(o["nightClock"], s.nightClock));
  ch(num(o["nightFrom"], s.nightFrom, 0, 23));
  ch(num(o["nightTo"], s.nightTo, 0, 23));
  ch(num(o["nightBrightness"], s.nightBrightness, 1, 255));
  ch(num(o["idleMode"], s.idleMode, 0, IDLE_COUNT - 1));
  ch(num(o["idleSec"], s.idleSec, 5, 3600));
  ch(num(o["rotateMask"], s.rotateMask, 1, (1 << SC_COUNT) - 1));
  // modules the sender hasn't heard of stay as they are: settings from an older version don't switch off what is new
  uint16_t m = s.modules;
  num(o["modules"], m, 0, MOD_ALL);
  const uint16_t known = o["modulesKnown"] | MOD_OLD;
  m = (m & known) | (s.modules & ~known);
  ch(m != s.modules, CHG_MODULES);
  s.modules = m;
  ch(tiles(o["cardOrder"], s.cardOrder));
  ch(order(o["iconOrder"], s.iconOrder, BAR_ICONS - 1));
  ch(flag(o["flip"], s.flip), CHG_DISPLAY);
  ch(flag(o["invert"], s.invert), CHG_DISPLAY);
  ch(flag(o["led"], s.led));
  ch(num(o["calX0"], s.calX0, -1000, 5000));
  ch(num(o["calX1"], s.calX1, -1000, 5000));
  ch(num(o["calY0"], s.calY0, -1000, 5000));
  ch(num(o["calY1"], s.calY1, -1000, 5000));
  char h[sizeof(s.hostname)];
  strlcpy(h, s.hostname, sizeof(h));
  if (str(o["hostname"], h, sizeof(h))) {
    char* w = h;
    for (char* p = h; *p; p++)
      if (isalnum((unsigned char)*p) || *p == '-') *w++ = tolower((unsigned char)*p);
    *w = 0;
    if (h[0] && strcmp(h, s.hostname)) {
      strlcpy(s.hostname, h, sizeof(s.hostname));
      ch(true, CHG_REBOOT);
    }
  }
  ch(str(o["tz"], s.tz, sizeof(s.tz)), CHG_TZ);
  ch(str(o["tzName"], s.tzName, sizeof(s.tzName)));
  // write-only: an empty password keeps the stored one, webPassClear removes it
  if (o["webPassClear"] | false) { ch(s.webPass[0]); s.webPass[0] = 0; }
  else if ((o["webPass"] | "")[0]) ch(str(o["webPass"], s.webPass, sizeof(s.webPass)));
  return c;
}
