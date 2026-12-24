// Runs the screens and rules on a PC: see run.mjs. Compiled with the ESP32 compiler.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/reent.h>
#include "../../src/config.h"
#include "../../src/feeds.h"
#include "../../src/screens.h"

// ---- provided by run.mjs ----
extern "C" {
// (noipa: the calls must stay as written)
__attribute__((noipa)) void host_log(const char*) { asm volatile("nop"); }
__attribute__((noipa)) void host_frame(const char*, const uint16_t*) { asm volatile("nop\nnop"); }

// ---- what the C library needs ----
extern char _end;
void* _sbrk_r(struct _reent*, ptrdiff_t n) { static char* p = &_end; char* o = p; p += n; return o; }
static struct _reent sReent;
struct _reent* __getreent() { return &sReent; }
int _write_r(struct _reent*, int, const void*, size_t n) { return n; }
int _read_r(struct _reent*, int, void*, size_t) { return 0; }
int _close_r(struct _reent*, int) { return 0; }
int _fstat_r(struct _reent*, int, struct stat*) { return -1; }
int _isatty_r(struct _reent*, int) { return 0; }
_off_t _lseek_r(struct _reent*, int, _off_t, int) { return 0; }
int _kill_r(struct _reent*, int, int) { return 0; }
int _getpid_r(struct _reent*) { return 1; }
int _gettimeofday_r(struct _reent*, struct timeval*, void*) { return 0; }
void _exit(int) { host_log("exit"); for (;;) {} }
void _lock_init(int*) {} void _lock_init_recursive(int*) {} void _lock_close(int*) {} void _lock_close_recursive(int*) {}
void _lock_acquire(int*) {} void _lock_acquire_recursive(int*) {} int _lock_try_acquire(int*) { return 0; }
int _lock_try_acquire_recursive(int*) { return 0; } void _lock_release(int*) {} void _lock_release_recursive(int*) {}
}

static Alarm mk(int h, int m, int days, bool on, bool used, const char* label) {
  Alarm a = {};
  a.hour = h; a.minute = m; a.days = days; a.on = on; a.used = used;
  strlcpy(a.label, label, sizeof(a.label));
  return a;
}
static DateNote dn(int y, int m, int d, int repeat, const char* name) {
  DateNote n = {};
  n.year = y; n.month = m; n.day = d; n.repeat = repeat;
  strlcpy(n.name, name, sizeof(n.name));
  return n;
}
static Settings cfg;
static Timer timer;
static Frame f;
static char missed[20];
static PriceHit hits[MAX_TICKERS];
static int sEvents[8];
bool gDevice = false;     // sim_device.cpp is running
void devEvent(uint8_t e);
void uiEvent(uint8_t e) { if (gDevice) devEvent(e); else sEvents[e & 7]++; }

static uint16_t whole[SCR_W * SCR_H], strips[SCR_W * SCR_H];
static int fails = 0, checks = 0;
void check(bool ok, const char* fmt, ...) {
  char b[200] = "FAIL ";
  va_list a;
  va_start(a, fmt);
  vsnprintf(b + 5, sizeof(b) - 5, fmt, a);
  va_end(a);
  checks++;
  if (!ok) { fails++; host_log(b); }
}

static void draw(const char* name) {
  notesUpdate(f);  // as ui.cpp does before each frame
  Canvas c = {strips, 0, 30};
  for (int y = 0; y < SCR_H; y += 30) {
    c.px = strips + y * SCR_W;
    c.y0 = y;
    c.y1 = y + 30;
    drawFrame(c, f);
  }
  int zones = gZoneCount;
  // every zone must be big enough to hit, on the screen, and clear of the others
  for (int i = 0; i < zones; i++) {
    const Zone& z = gZones[i];
    check(z.w >= 40 && z.h >= 28, "%s: zone %d (action %d) is only %dx%d", name, i, z.act, z.w, z.h);
    check(z.x >= 0 && z.y >= 0 && z.x + z.w <= SCR_W && z.y + z.h <= SCR_H, "%s: zone %d leaves the screen", name, i);
    for (int j = 0; j < i; j++) {
      const Zone& o = gZones[j];
      check(z.x >= o.x + o.w || o.x >= z.x + z.w || z.y >= o.y + o.h || o.y >= z.y + z.h, "%s: zones %d and %d overlap", name, j, i);
    }
  }
  Canvas w = {whole, 0, SCR_H};
  drawFrame(w, f);
  check(!memcmp(whole, strips, sizeof(whole)), "%s: strips differ from the whole picture", name);
  host_frame(name, strips);
}

static void setTime(time_t t) {
  f.now = t;
  f.clockOk = t > CLOCK_VALID;
  localtime_r(&t, &f.tm);
  f.nextAlarm = alarmNextAny(cfg.alarms, t, nullptr);
  skyUpdate(f.sky, cfg, t);
}
static time_t at(int y, int mo, int d, int h, int mi, int s = 0) {
  struct tm t = {};
  t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi; t.tm_sec = s; t.tm_isdst = -1;
  return mktime(&t);
}
static void zoneTz(const char* z) { setenv("TZ", z, 1); tzset(); }
static bool tap(int x, int y) {
  draw("");
  return uiTapAt(f, x, y, false);
}
static void taps(int n, int x, int y) {  // the same button again and again
  draw("");
  while (n--) uiTapAt(f, x, y, false);
}

extern char** environ;
extern "C" void sim_init() {
  static char* none[1];
  environ = none;
  _REENT_INIT_PTR(&sReent);
  extern void (*__init_array_start[])(); extern void (*__init_array_end[])();
  for (auto p = __init_array_start; p < __init_array_end; p++) (*p)();
}

// A full watchlist: the default one, and the rest of what was recorded
void fillTickers(Settings& s) {
  static const char* const MORE[][2] = {{"VFV.TO", "VFV"}, {"QQC.TO", "QQC"}, {"CSU.TO", "CSU"}, {"TOI.V", "TOI"}};
  for (int i = 0; i < 4; i++) {
    strcpy(s.tickers[4 + i].symbol, MORE[i][0]);
    strcpy(s.tickers[4 + i].name, MORE[i][1]);
  }
}

// Loads the recorded answers of the data services.
extern "C" int sim_feeds(const char* wx, const char* quotes) {
  configDefaults(cfg);
  fillTickers(cfg);
  JsonDocument filt, d;
  weatherFilter(filt);
  check(!deserializeJson(d, wx, DeserializationOption::Filter(filt)) && weatherParse(d, f.wx), "weather answer not understood");
  check(f.wx.nHours == 24 && f.wx.nDays == 5, "weather: %d hours, %d days", f.wx.nHours, f.wx.nDays);
  filt.clear();
  d.clear();
  quotesFilter(filt);
  check(!deserializeJson(d, quotes, DeserializationOption::Filter(filt)), "quotes answer not understood");
  int n = quotesParse(d, cfg.tickers, f.q, 1);
  check(n == MAX_TICKERS, "quotes: %d of %d symbols found", n, MAX_TICKERS);
  for (Quote& q : f.q) check(q.price > 0 && q.lo <= q.hi && q.lo52 <= q.hi52 && q.n > 2 && q.n <= SPARK_MAX && q.span > 0, "quote values");
  d.clear();
  deserializeJson(d, "{\"error\":true}");
  Weather w;
  check(!weatherParse(d, w) && quotesParse(d, cfg.tickers, f.q, 2) == 0, "an error answer was accepted");
  char url[400];
  quotesUrl(url, sizeof(url), cfg.tickers);
  check(strstr(url, "symbols=SPY,QQQ,GC%3DF,BTC-USD,VFV.TO,QQC.TO,CSU.TO,TOI.V") != nullptr, "url %s", url);
  f.wx.ts = 1;
  return fails;
}

static void near(const char* what, time_t got, time_t want, int tol) {
  check(labs((long)(got - want)) <= tol, "%s: %ld s off", what, (long)(got - want));
}

extern "C" int sim_tests() {
  // -- moon, against published times (UTC)
  zoneTz("UTC0");
  near("new moon 2000-01-06", moonNext(at(2000, 1, 1, 0, 0), 0), at(2000, 1, 6, 18, 14), 900);
  near("new moon 2024-04-08", moonNext(at(2024, 4, 1, 0, 0), 0), at(2024, 4, 8, 18, 21), 900);
  near("new moon 2026-08-12", moonNext(at(2026, 8, 1, 0, 0), 0), at(2026, 8, 12, 17, 37), 900);
  near("full moon 2024-03-25", moonNext(at(2024, 3, 12, 0, 0), 180), at(2024, 3, 25, 7, 0), 900);
  near("first quarter 2024-04-15", moonNext(at(2024, 4, 9, 0, 0), 90), at(2024, 4, 15, 19, 13), 900);
  time_t fm = moonNext(at(2026, 12, 1, 0, 0), 180), fm2 = moonNext(fm, 180);
  check(fm2 - fm > 29 * 86400 && fm2 - fm < 30 * 86400, "full moons %ld s apart", (long)(fm2 - fm));
  check(!strcmp(moonName(moonAge(fm)), "Full moon") && moonLit(moonAge(fm)) > 0.999f, "full moon name");
  // -- sun at the poles' side of things
  check(sunTimes(78.2, 15.6, at(2026, 6, 21, 11, 0)).kind == SUN_ALWAYS_UP, "midnight sun");
  check(sunTimes(78.2, 15.6, at(2026, 12, 21, 11, 0)).kind == SUN_ALWAYS_DOWN, "polar night");
  // equinox at the equator: about 12 h 7 min
  SunTimes q = sunTimes(0, 0, at(2026, 3, 20, 12, 0));
  near("equator day length", q.set - q.rise, 12 * 3600 + 6 * 60 + 40, 60);

  // -- alarms, New York rules
  zoneTz("EST5EDT,M3.2.0,M11.1.0");
  Alarm a = {7, 0, 0x3E, true, true, ""};
  near("weekday from Friday 8:00", alarmNext(a, at(2026, 12, 18, 8, 0)), at(2026, 12, 21, 7, 0), 0);
  near("same day", alarmNext(a, at(2026, 12, 21, 6, 59, 59)), at(2026, 12, 21, 7, 0), 0);
  near("not twice", alarmNext(a, at(2026, 12, 21, 7, 0)), at(2026, 12, 22, 7, 0), 0);
  a.days = 1;
  near("across the clock change", alarmNext(a, at(2026, 3, 7, 12, 0)), at(2026, 3, 8, 7, 0), 0);
  check(at(2026, 3, 8, 7, 0) - at(2026, 3, 7, 7, 0) == 23 * 3600, "summer time not applied");
  a.hour = 2; a.minute = 30;  // doesn't exist on that day: still rings once, that morning
  time_t skip = alarmNext(a, at(2026, 3, 7, 12, 0));
  check(skip > at(2026, 3, 8, 1, 0) && skip < at(2026, 3, 8, 4, 0), "alarm in the skipped hour");
  check(alarmNext(a, skip) == at(2026, 3, 15, 2, 30), "skipped hour rings twice");
  a.hour = 1;  // happens twice on 1 November
  time_t twice = alarmNext(a, at(2026, 10, 31, 12, 0));
  check(alarmNext(a, twice) == at(2026, 11, 8, 1, 30), "repeated hour rings twice");
  a.days = 0; a.hour = 6;
  near("once, tomorrow", alarmNext(a, at(2026, 12, 31, 23, 0)), at(2027, 1, 1, 6, 30), 0);
  a.on = false;
  check(!alarmNext(a, at(2026, 1, 1, 0, 0)), "an alarm that is off rings");

  Alarm l[MAX_ALARMS] = {};
  l[2] = mk(7, 0, 127, true, true, "");
  AlarmWatch w = {};
  int rings = 0, first = -1;
  for (int s = -5; s < 90000; s += 1) {
    int r = w.poll(l, at(2026, 12, 21, 6, 59, 0) + s, 1);
    if (r >= 0) { rings++; if (first < 0) first = s; }
  }
  check(rings == 2 && first == 60, "rang %d times in 25 h, first after %d s", rings, first);
  w.reset();
  check(w.poll(l, at(2026, 12, 21, 7, 0, 30), 1) == -1, "restart 30 s after the alarm rings again");
  w.reset();
  w.poll(l, at(2026, 12, 21, 6, 58, 0), 1);
  check(w.poll(l, at(2026, 12, 21, 7, 2, 0), 1) == 2, "alarm lost while the device was busy");
  w.reset();
  w.poll(l, at(2026, 12, 21, 6, 0, 0), 1);
  check(w.poll(l, at(2026, 12, 21, 9, 0, 0), 1) == -1, "a clock set forward rings an old alarm");
  w.poll(l, at(2026, 12, 21, 6, 59, 0), 1);
  check(w.poll(l, at(2026, 12, 21, 7, 0, 0), 1) == 2, "no alarm after the clock was put back");
  l[2].on = false;
  w.poll(l, at(2026, 12, 22, 6, 59, 0), 1);
  check(w.poll(l, at(2026, 12, 22, 7, 0, 0), 1) == -1, "an alarm switched off rings");
  check(w.poll(l, 1000, 1) == -1, "rings before the clock is set");

  // -- timer, across the wrap of millis()
  Timer t = {};
  t.setS = 300;
  uint32_t m = 0xFFFFF000u;
  t.start(m);
  check(t.left(m + 60000) == 240000, "timer left %u", (unsigned)t.left(m + 60000));
  t.pause(m + 60000);
  check(t.left(m + 999999) == 240000 && !t.done(m + 999999), "a paused timer runs");
  t.start(m + 100000);
  t.add(m + 100000, 60);
  check(t.left(m + 100000) == 300000, "+1 minute");
  check(!t.done(m + 399999) && t.done(m + 400000) && !t.done(m + 400001), "timer end");
  t.setS = 60;
  t.add(0, -60);
  check(t.setS == 60, "shorter than a minute");

  // -- text
  char b[40];
  const struct { float v; const char* s; } P[] = {{87.65f, "87.65"}, {0.1234f, "0.1234"}, {999.996f, "1,000.00"}, {5012.4f, "5,012.40"},
    {47067.19f, "47,067"}, {-12.3f, "-12.30"}, {-1234.5f, "-1,234.50"}, {1234567, "1,234,567"}, {0, "0.00"}, {-0.5f, "-0.5000"}, {-12345, "-12,345"}};
  for (auto& p : P) { fmtPrice(b, sizeof(b), p.v); check(!strcmp(b, p.s), "price %s, expected %s", b, p.s); }
  alarmDaysText(0x0A, b, sizeof(b));
  check(!strcmp(b, "Mon, Wed"), "days %s", b);
  check(hourIn(23, 22, 7) && hourIn(3, 22, 7) && !hourIn(7, 22, 7) && !hourIn(12, 22, 7) && !hourIn(5, 5, 5), "night hours");

  // -- settings: out and back, limits, secrets
  Settings s, r;
  configDefaults(s);
  s.alarms[0] = mk(6, 45, 0x3E, true, true, "Caf\xC3\xA9");
  strcpy(s.webPass, "secret");
  const uint8_t CO[] = {5, 1, 2}, IO[] = {4, 5, 1, 3, 2};
  memcpy(s.cardOrder, CO, 3);
  memcpy(s.iconOrder, IO, 5);
  s.homeTickers = 0xFF & ~2;  // the second one not on Home
  s.alerts[1] = {512.25f, 0, 2.5f};
  s.alerts[3] = {0, 40000, 0};
  s.dates[0] = dn(2020, 2, 29, DR_YEAR, "Zo\xC3\xAB");
  s.dates[1] = dn(2026, 12, 28, DR_2WEEKS, "Bins");
  s.dateDays = -1;
  s.rainPct = 0;
  s.autoBright = true;
  s.darkBrightness = 77;
  JsonDocument d;
  configToJson(s, d.to<JsonObject>(), true);
  configDefaults(r);
  configFromJson(r, d.as<JsonObjectConst>());
  JsonDocument d2;
  configToJson(r, d2.to<JsonObject>(), true);
  check(d == d2 && !strcmp(r.webPass, "secret"), "settings don't survive saving");
  check(!memcmp(r.cardOrder, CO, 3) && !memcmp(r.iconOrder, IO, 5), "orders don't survive saving");
  check(r.alerts[1].above == 512.25f && r.alerts[1].move == 2.5f && r.alerts[3].below == 40000 && !r.alerts[0].above, "alerts don't survive saving");
  check(r.dates[0].day == 29 && r.dates[1].repeat == DR_2WEEKS && !strcmp(r.dates[0].name, "Zo\xC3\xAB") && !r.dates[2].name[0] && r.dateDays == -1, "dates don't survive saving");
  check(!r.rainPct && r.autoBright && r.darkBrightness == 77, "rain and light don't survive saving");
  check(r.onHome(0) && !r.onHome(1) && r.onHome(2) && !r.onHome(7), "shown on Home: %02x", r.homeTickers);
  check(configFromJson(r, d.as<JsonObjectConst>()) == 0, "unchanged settings count as a change");
  configToJson(s, d.to<JsonObject>(), false);
  check(d["webPass"].isNull() && d["webPassSet"] == true, "password readable");
  deserializeJson(d, "{\"brightness\":9999,\"theme\":-4,\"hostname\":\"My Clock!\",\"tickers\":[{\"s\":\" ab<c.to \"},{\"s\":\"\"},{\"s\":\"^gspc\",\"n\":\"S&P 500\"}],"
                     "\"alarms\":[{\"h\":25,\"m\":5},{\"x\":1}],\"locName\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\xC3\xA9\"}");
  uint32_t c = configFromJson(r, d.as<JsonObjectConst>());
  check(r.brightness == 255 && r.theme == 0 && !strcmp(r.hostname, "myclock") && (c & CHG_REBOOT), "limits: host %s", r.hostname);
  check(!strcmp(r.tickers[0].symbol, "ABC.TO") && !strcmp(r.tickers[1].symbol, "^GSPC") && !r.tickers[2].symbol[0] && (c & CHG_TICKERS), "tickers %s", r.tickers[0].symbol);
  check(r.alarms[0].hour == 23 && r.alarms[0].used && !r.alarms[1].used, "alarm limits");
  check(strlen(r.locName) == 31, "a letter was cut in half (%d)", (int)strlen(r.locName));
  check(!strcmp(r.webPass, "secret"), "password lost");
  deserializeJson(d, "{\"dates\":[{\"d\":20261301,\"n\":\"a\"},{\"d\":20260230,\"n\":\"b\"},{\"d\":20261224,\"n\":\"  \"},{\"n\":\"c\"},7,{\"d\":20261224,\"r\":9,\"n\":\"d\"}],"
                     "\"dateDays\":99,\"rainPct\":-3,\"darkBrightness\":0,\"tickers\":[{\"s\":\"A\",\"above\":-4,\"below\":\"x\",\"move\":1e9}]}");
  configFromJson(r, d.as<JsonObjectConst>());
  check(!strcmp(r.dates[0].name, "d") && r.dates[0].repeat == DR_COUNT - 1 && !r.dates[1].name[0], "date limits: %s", r.dates[0].name);
  check(r.dateDays == 30 && r.rainPct == 0 && r.darkBrightness == 5 && r.alerts[0].above == 0 && r.alerts[0].below == 0 && r.alerts[0].move == 1000, "more limits");

  // everything filled to the brim must fit in one entry of the flash store (4000 bytes with the closing zero)
  configDefaults(s);
  auto full = [](char* b, size_t n) { memset(b, 'W', n - 1); b[n - 1] = 0; };
  for (Alarm& x : s.alarms) { x = mk(23, 59, 127, true, true, ""); full(x.label, sizeof(x.label)); }
  for (int i = 0; i < MAX_TICKERS; i++) {
    full(s.tickers[i].symbol, sizeof(s.tickers[i].symbol));
    full(s.tickers[i].name, sizeof(s.tickers[i].name));
    s.alerts[i] = {98765.43f, 12345.67f, 12.75f};
  }
  for (DateNote& x : s.dates) { x = dn(2026, 12, 28, DR_MONTH, ""); full(x.name, sizeof(x.name)); }
  full(s.locName, sizeof(s.locName)); full(s.hostname, sizeof(s.hostname)); full(s.tz, sizeof(s.tz)); full(s.tzName, sizeof(s.tzName)); full(s.webPass, sizeof(s.webPass));
  s.lat = -51.47791f; s.lon = -120.12345f;
  d.clear();
  configToJson(s, d.to<JsonObject>(), true);
  size_t len = measureJson(d);
  check(!d.overflowed() && len < 3900, "full settings take %d bytes", (int)len);
  return fails;
}

// Sunrise and sunset next to Open-Meteo's own, for the recorded place and day.
extern "C" void sim_sun(const char* wx, int lat100, int lon100) {
  JsonDocument d;
  deserializeJson(d, wx);
  for (int i = 0; i < 5; i++) {
    time_t rise = d["daily"]["sunrise"][i], set = d["daily"]["sunset"][i];
    SunTimes s = sunTimes(lat100 / 100.0, lon100 / 100.0, (time_t)(d["daily"]["time"][i] | 0L) + 43200);
    near("sunrise", s.rise, rise, 90);
    near("sunset", s.set, set, 90);
  }
}

static void demo(time_t now) {
  configDefaults(cfg);
  fillTickers(cfg);
  cfg.locSet = true;
  cfg.lat = 40.71f; cfg.lon = -74.01f;
  strcpy(cfg.locName, "New York");
  cfg.alarms[0] = mk(7, 0, 0x3E, true, true, "Work");
  cfg.alarms[1] = mk(8, 30, 0x41, true, true, "");
  cfg.alarms[2] = mk(16, 15, 0x0A, false, true, "Piano lesson");
  f.cfg = &cfg;
  f.timer = &timer;
  f.missed = missed;
  f.hits = hits;
  memset(hits, 0, sizeof(hits));
  timer = {};
  timer.setS = 300;
  f.wifi = true;
  f.rssi = -57;
  f.ms = 101000;
  strcpy(f.ip, "192.168.1.20");
  strcpy(f.ssid, "your Wi-Fi");
  gUi = {};
  setTime(now);
}

extern "C" int sim_screens(int now32) {
  zoneTz("EST5EDT,M3.2.0,M11.1.0");
  time_t now = now32;
  demo(now);
  draw("home");
  static const char* const N[] = {"", "weather", "sky", "timer", "alarms", "markets"};
  for (int i = 1; i < SC_COUNT; i++) {
    check(tap(i * 53 + 26, 225) && gUi.screen == i, "icon %d", i);
    draw(N[i]);
  }
  // Markets: next page, then a chart
  check(tap(290, 16) && gUi.page == 1, "page button");
  draw("markets2");
  check(tap(100, 60) && gUi.mode == MD_QUOTE, "ticker row");
  draw("quote-cad");
  int8_t sel = gUi.sel;
  gUi.sel = 0;
  draw("quote");
  gUi.sel = sel;
  tap(100, 100);
  check(gUi.mode == MD_SCREENS, "back from the chart");
  // Timer: pick a preset, run, pause
  uiGo(SC_TIMER);
  tap(210, 80);
  check(timer.setS == 600, "preset");
  tap(280, 128);
  check(timer.setS == 660, "one minute more");
  tap(240, 176);
  check(timer.state == TM_RUN, "start");
  f.ms += 200500;
  draw("timer-run");
  uiGo(SC_HOME);
  draw("home-timer");
  uiGo(SC_TIMER);
  tap(240, 30);
  draw("timer-pause");
  tap(240, 160);
  check(timer.state == TM_IDLE, "cancel");
  timer.setS = 5400;
  timer.start(f.ms);
  draw("timer-long");
  timer.cancel();
  // Alarms: new alarm at 6:58 on Monday
  uiGo(SC_ALARMS);
  check(tap(280, 18) && gUi.mode == MD_EDIT, "add");
  tap(30, 76);
  tap(190, 76);
  tap(190, 76);
  tap(70, 155);
  check(gUi.draft.hour == 6 && gUi.draft.minute == 58 && gUi.draft.days == 2, "edit %d:%d %d", gUi.draft.hour, gUi.draft.minute, gUi.draft.days);
  draw("alarm-edit");
  sEvents[EV_SAVE] = 0;
  tap(160, 210);
  check(cfg.alarms[3].used && cfg.alarms[3].minute == 58 && sEvents[EV_SAVE] == 1 && gUi.screen == SC_ALARMS, "save");
  tap(285, 38 + 2 * 33 + 15);
  check(cfg.alarms[2].on, "switch");
  tap(100, 38 + 15);
  check(gUi.mode == MD_EDIT && gUi.sel == 0, "edit row");
  tap(270, 18);
  check(!cfg.alarms[0].used && gUi.mode == MD_SCREENS, "delete");
  cfg.alarms[0] = mk(5, 5, 127, true, true, "A long label ok");
  cfg.alarms[4] = mk(12, 0, 0x2A, true, true, "");
  setTime(now);
  draw("alarms-full");
  // Info
  uiGo(SC_HOME);
  check(tap(300, 18) && gUi.mode == MD_INFO, "settings icon");
  draw("info");
  tap(280, 156);
  check(cfg.brightness == 217, "brightness");
  f.wifi = false;
  draw("info-offline");
  uiGo(SC_HOME);
  draw("home-offline");
  f.wifi = true;
  // Ringing and night
  f.ring = RK_ALARM;
  strcpy(f.ringLabel, "Work");
  setTime(at(2026, 12, 24, 7, 0));
  gUi.mode = MD_RING;
  draw("ring-alarm");
  check(tap(90, 200) && sEvents[EV_SNOOZE] == 1 && tap(250, 200) && sEvents[EV_STOP] == 1, "ring buttons");
  f.ring = RK_TIMER;
  timer.endMs = f.ms / 1000 * 1000 - 42000;
  f.ms = timer.endMs + 42000;
  draw("ring-timer");
  gUi.mode = MD_NIGHT;
  setTime(at(2026, 12, 24, 2, 41));
  draw("night");
  // First start: nothing known yet
  demo(0);
  configDefaults(cfg);
  fillTickers(cfg);
  Weather wx = f.wx;
  memset(&f.wx, 0, sizeof(f.wx));
  Quote keep[MAX_TICKERS];
  memcpy(keep, f.q, sizeof(keep));
  memset(f.q, 0, sizeof(f.q));
  draw("first-home");
  setTime(now);
  draw("first-home-clock");
  uiGo(SC_WEATHER); draw("first-weather");
  uiGo(SC_SKY); draw("first-sky");
  uiGo(SC_MARKETS); draw("first-markets");
  uiGo(SC_ALARMS); draw("first-alarms");
  memset(cfg.tickers, 0, sizeof(cfg.tickers));
  uiGo(SC_MARKETS); draw("no-tickers");
  uiGo(SC_HOME); draw("no-tickers-home");
  memcpy(f.q, keep, sizeof(keep));
  f.wx = wx;
  return fails;
}

// Home with every set of cards, and the bar without the screens that are off
extern "C" int sim_modules(int now32) {
  demo(now32);
  draw("");
  int odd = 0;  // the bell in the bar is the same on both sides
  for (int y = 208; y < 237; y++)
    for (int d = 1; d < 14; d++) odd += whole[y * SCR_W + 239 - d] != whole[y * SCR_W + 239 + d];
  check(!odd, "bell: %d pixels differ from the other side", odd);
  check(cfg.modules == MOD_ALL && MOD_ALL == 126 && cfg.screens() == 63, "all on: %d", cfg.modules);
  char n[24];
  for (int i = 0; i < 8; i++) {
    cfg.modules = (i & 1 ? 1 << SC_WEATHER : 0) | (i & 2 ? 1 << SC_SKY : 0) | (i & 4 ? 1 << SC_MARKETS : 0) |
                  (i & 1 ? 0 : 1 << SC_TIMER) | (i == 0 || i == 5 ? 1 << SC_ALARMS : 0);
    f.nextAlarm = cfg.has(SC_ALARMS) ? alarmNextAny(cfg.alarms, f.now, nullptr) : 0;  // as ui.cpp does
    snprintf(n, sizeof(n), "modules-%d", i);
    draw(n);
    int nav = 0;
    for (int z = 0; z < gZoneCount; z++) {
      if (gZones[z].y < 128) continue;  // cards and icons
      check(cfg.has(gZones[z].arg), "%s leads to a screen that is off: %d", n, gZones[z].arg);
      nav += gZones[z].y > 200;
    }
    check(nav == __builtin_popcount(cfg.screens()), "%s: %d icons", n, nav);
    tap(60, 18);
    check(gUi.mode == MD_SCREENS, "no calendar");
  }
  cfg.modules = 1 << MOD_CALENDAR;
  f.nextAlarm = 0;
  draw("modules-none");
  check(gZoneCount == 2 && tap(60, 18) && gUi.mode == MD_CAL, "calendar and settings only: %d", gZoneCount);
  draw("modules-calendar");
  check(tap(160, 222) && gUi.mode == MD_SCREENS, "and back");
  cfg.modules = 1 << SC_TIMER;
  timer.start(f.ms);
  draw("modules-timer");
  timer.cancel();
  uiGo(SC_HOME);
  uiNext(cfg, cfg.screens());
  check(gUi.screen == SC_TIMER, "next skips what is off");
  uiNext(cfg, cfg.screens());
  check(gUi.screen == SC_HOME, "and comes round");
  Settings s = cfg;
  JsonDocument d;
  deserializeJson(d, "{\"modules\":2}");
  check((configFromJson(s, d.as<JsonObjectConst>()) & CHG_MODULES) && s.has(SC_WEATHER) && !s.has(SC_TIMER) && s.has(SC_HOME), "set from the page");
  deserializeJson(d, "{\"theme\":1}");
  configFromJson(s, d.as<JsonObjectConst>());
  check(s.modules == 2, "left alone by older settings");
  cfg.modules = MOD_ALL;
  return fails;
}

// The Markets card on Home: only the ticked ones, each in turn
static uint32_t cardSum() {
  Canvas w = {whole, 0, SCR_H};
  drawFrame(w, f);
  uint32_t h = 2166136261u;
  for (int y = 128; y < 200; y++)
    for (int x = 216; x < 312; x++) h = (h ^ whole[y * SCR_W + x]) * 16777619u;
  return h;
}
static bool marketsOnHome() {
  for (int z = 0; z < gZoneCount; z++)
    if (gZones[z].y >= 128 && gZones[z].y < 200 && gZones[z].arg == SC_MARKETS) return true;
  return false;
}
extern "C" int sim_home_tickers(int now32) {
  demo(now32);
  uint32_t one[MAX_TICKERS];
  for (int i = 0; i < MAX_TICKERS; i++) {
    cfg.homeTickers = 1 << i;
    one[i] = cardSum();
    for (int j = 0; j < i; j++) check(one[i] != one[j], "cards %d and %d look the same", i, j);
    f.ms += 6000;
    check(cardSum() == one[i], "a single one stays");
    f.ms -= 6000;
  }
  for (int mask : {0xFF, 0x0A, 0x81, 0x70}) {
    cfg.homeTickers = mask;
    int seen = 0, last = -1;
    for (int k = 0; k < 8; k++) {
      f.ms = 1000 + k * 6000;
      uint32_t h = cardSum();
      int i = 0;
      while (i < MAX_TICKERS && one[i] != h) i++;
      check(i < MAX_TICKERS && (mask >> i & 1) && i != last, "mask %02x, turn %d: %d", mask, k, i);
      seen |= 1 << i;
      last = i;
    }
    check(seen == mask, "mask %02x: only %02x seen", mask, seen);
  }
  draw("home-tickers");
  cfg.homeTickers = 0;
  draw("home-tickers-none");
  check(!marketsOnHome(), "none ticked, but a card");
  cfg.modules = 1 << SC_MARKETS;
  draw("home-tickers-only");
  check(!marketsOnHome(), "none ticked, but the only card");
  cfg.modules = MOD_ALL;
  uiGo(SC_MARKETS);
  draw("home-tickers-markets");
  int rows = 0;
  for (int z = 0; z < gZoneCount; z++) rows += gZones[z].y >= 30 && gZones[z].y < 200;
  check(rows == 4, "Markets shows them all: %d", rows);
  uiGo(SC_HOME);
  memset(cfg.tickers, 0, sizeof(cfg.tickers));
  draw("");
  check(marketsOnHome(), "an empty list says so");

  // from the page: a tick alone keeps the prices, and older lists are all on
  Settings s;
  configDefaults(s);
  JsonDocument d;
  deserializeJson(d, "{\"tickers\":[{\"s\":\"SPY\"},{\"s\":\"\",\"home\":false},{\"s\":\"QQQ\",\"home\":false},{\"s\":\"GC=F\",\"n\":\"Gold\",\"home\":true},{\"s\":\"BTC-USD\",\"n\":\"Bitcoin\"}]}");
  check(configFromJson(s, d.as<JsonObjectConst>()) == CHG_ANY && s.homeTickers == 0xFD, "tick: %02x", s.homeTickers);
  check(!configFromJson(s, d.as<JsonObjectConst>()), "the same again is no change");
  deserializeJson(d, "{\"theme\":1}");
  configFromJson(s, d.as<JsonObjectConst>());
  check(s.homeTickers == 0xFD, "left alone by other settings");
  deserializeJson(d, "{\"tickers\":[{\"s\":\"SPY\",\"n\":\"\"},{\"s\":\"QQQ\",\"n\":\"\"}]}");
  configFromJson(s, d.as<JsonObjectConst>());
  check(s.onHome(0) && s.onHome(1) && !s.onHome(2), "a list from before");
  return fails;
}

// The order of cards, icons and symbols
static bool sameOrder(const uint8_t* a, std::initializer_list<int> b) {
  for (int x : b) if (*a++ != x) return false;
  return true;
}
extern "C" int sim_order(int now32) {
  demo(now32);
  static uint16_t part[6][96 * 72];
  auto grab = [&](int slot, uint16_t* out) {
    Canvas w = {whole, 0, SCR_H};
    drawFrame(w, f);
    for (int y = 0; y < 72; y++) memcpy(out + y * 96, whole + (128 + y) * SCR_W + 8 + slot * 104, 96 * 2);
  };
  for (int i = 0; i < 3; i++) grab(i, part[i]);
  // every order of the cards: the same three pictures, elsewhere, and they open the right screen
  const uint8_t ID[] = {SC_WEATHER, SC_SKY, SC_MARKETS};
  for (int a = 0; a < 3; a++)
    for (int b = 0; b < 3; b++) {
      if (a == b) continue;
      const int o[] = {a, b, 3 - a - b};
      for (int i = 0; i < 3; i++) cfg.cardOrder[i] = ID[o[i]];
      draw("");
      for (int i = 0; i < 3; i++) {
        grab(i, part[3]);
        int odd = 0;  // the shades at a slanted edge may differ by one step with the place
        for (int k = 0; k < 96 * 72; k++) odd += part[3][k] != part[o[i]][k];
        check(odd < 60, "card %d in place %d: %d pixels differ", o[i], i, odd);
        uiGo(SC_HOME);
        check(tap(8 + i * 104 + 48, 164) && gUi.screen == ID[o[i]], "card %d in place %d opens %d", o[i], i, gUi.screen);
        uiGo(SC_HOME);
      }
    }
  // the bar: Home first, the others as set, and "next" goes the same way
  const uint8_t IO[] = {SC_MARKETS, SC_TIMER, SC_WEATHER, SC_ALARMS, SC_SKY};
  memcpy(cfg.iconOrder, IO, sizeof(IO));
  draw("order");
  for (int i = 0; i < SC_COUNT; i++) {
    int want = i ? IO[i - 1] : (int)SC_HOME;
    check(tap(i * 53 + 26, 225) && gUi.screen == want, "icon %d opens %d", i, gUi.screen);
    uiNext(cfg, cfg.screens());
    check(gUi.screen == (i < 5 ? IO[i] : (int)SC_HOME), "after %d comes %d", want, gUi.screen);
  }
  cfg.modules = MOD_ALL & ~(1 << SC_TIMER | 1 << SC_SKY);
  uiGo(SC_HOME);
  draw("order-modules");
  check(tap(3 * 80 + 40, 225) && gUi.screen == SC_ALARMS, "last of four: %d", gUi.screen);
  uiGo(SC_MARKETS);
  uiNext(cfg, cfg.screens());
  check(gUi.screen == SC_WEATHER, "skips what is off");
  cfg.modules = MOD_ALL;

  // from the page: nonsense can't lose or double anything
  Settings s;
  configDefaults(s);
  check(sameOrder(s.cardOrder, {1, 2, 5}) && sameOrder(s.iconOrder, {1, 2, 3, 4, 5}), "as before by default");
  JsonDocument d;
  auto set = [&](const char* js) { deserializeJson(d, js); return configFromJson(s, d.as<JsonObjectConst>()); };
  check(set("{\"cardOrder\":[5,1,2],\"iconOrder\":[5,4,3,2,1]}") == CHG_ANY && sameOrder(s.cardOrder, {5, 1, 2}) && sameOrder(s.iconOrder, {5, 4, 3, 2, 1}), "new order");
  check(!set("{\"cardOrder\":[5,1,2],\"iconOrder\":[5,4,3,2,1],\"theme\":0}"), "the same again is no change");
  check(set("{\"cardOrder\":[2,2,0,3,99,-1,\"1\",null,300,2,2,2],\"iconOrder\":[0,3]}") && sameOrder(s.cardOrder, {2, 5, 1}) && sameOrder(s.iconOrder, {3, 5, 4, 2, 1}), "nonsense");
  check(!set("{\"cardOrder\":[],\"iconOrder\":7}") && sameOrder(s.cardOrder, {2, 5, 1}), "nothing given");

  // symbols: the prices move with them
  Ticker was[MAX_TICKERS], now[MAX_TICKERS] = {};
  static Quote q[MAX_TICKERS], q0[MAX_TICKERS];
  memcpy(was, cfg.tickers, sizeof(was));
  memcpy(q0, f.q, sizeof(q0));
  const int P[] = {3, -1, 0, 7, 1};
  for (int i = 0; i < 5; i++) {
    if (P[i] < 0) strcpy(now[i].symbol, "NEW");
    else now[i] = was[P[i]];
  }
  strcpy(now[0].name, "Coin");  // only another name
  memcpy(q, q0, sizeof(q));
  quotesMove(was, now, q);
  for (int i = 0; i < 5; i++) check(P[i] < 0 ? !q[i].ts : q[i].ts && !memcmp(&q[i], &q0[P[i]], sizeof(Quote)), "price %d", i);
  check(!q[5].ts && !q[6].ts && !q[7].ts, "prices of what is gone");
  return fails;
}

// Rain, dates and price alerts, and the line on Home that tells about them
static const char* note(int i) { return i < f.nNotes ? f.notes[i].text : ""; }
static void says(const char* what, std::initializer_list<const char*> want) {
  notesUpdate(f);
  check(f.nNotes == (int)want.size(), "%s: %d notes, %s", what, f.nNotes, note(0));
  int i = 0;
  for (const char* w : want) { check(!strcmp(note(i), w), "%s: %s, not %s", what, note(i), w); i++; }
}
extern "C" int sim_notes(int now32) {
  // -- dates. Day numbers, against the weekday rule
  DateNote d = dn(1970, 1, 1, DR_WEEK, "x");
  for (int i = 0; i < 2400; i += 7) {
    Month m = monthAt(1970, i);
    for (int k = 1; k <= m.days; k++) check(dateOn(d, m.year, m.month, k) == ((m.first + k - 1) % 7 == 4), "Thursdays: %d-%d-%d", m.year, m.month + 1, k);
  }
  zoneTz("EST5EDT,M3.2.0,M11.1.0");
  struct tm t = {};
  auto in = [&](int y, int mo, int da, int max) { t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = da; return dateIn(d, t, max); };
  d = dn(2020, 2, 29, DR_YEAR, "leap");
  check(in(2026, 2, 26, 9) == 2 && in(2028, 2, 26, 9) == 3 && in(2026, 2, 28, 0) == 0, "29 February");
  check(in(2026, 12, 24, 30) == -1, "not in the next 30 days");
  d = dn(2027, 1, 2, DR_ONCE, "once");
  check(in(2026, 12, 30, 5) == 3 && in(2027, 1, 3, 30) == -1 && in(2026, 1, 1, 5) == -1, "once, over New Year");
  d = dn(2026, 12, 28, DR_2WEEKS, "bins");
  check(in(2026, 12, 21, 7) == 7 && in(2026, 12, 29, 30) == 13 && in(2026, 12, 14, 7) == -1, "every two weeks, from the first");
  d = dn(2026, 1, 31, DR_MONTH, "month");
  check(in(2026, 2, 27, 9) == 1 && in(2026, 4, 30, 9) == 0 && in(2026, 5, 1, 30) == 30 && in(2025, 12, 31, 30) == -1, "every month, on its last day");
  d.name[0] = 0;
  check(in(2026, 1, 31, 30) == -1, "no name, no date");

  // -- rain
  demo(now32);
  Weather keep = f.wx, &w = f.wx;
  cfg.rainPct = 50;
  w.cond = CD_CLOUDY;
  w.hour0 = at(2026, 12, 23, 10, 0);
  setTime(at(2026, 12, 23, 10, 20));
  memset(w.hRain, 0, sizeof(w.hRain));
  for (uint8_t& k : w.hCond) k = CD_CLOUDY;
  for (float& k : w.hTemp) k = 5;
  says("dry", {});
  w.hRain[6] = 70;  // for the hour that ends at 16:00
  says("rain", {"Rain at 15:00, 70%"});
  cfg.rainPct = 71;
  says("less than asked for", {});
  cfg.rainPct = 0;
  says("switched off", {});
  cfg.rainPct = 70;
  w.hCond[6] = CD_SNOW;
  says("snow", {"Snow at 15:00, 70%"});
  w.hCond[6] = CD_STORM;
  cfg.h24 = false;
  says("storm", {"Thunderstorm at 3:00 pm, 70%"});
  cfg.h24 = true;
  w.hCond[6] = CD_COUNT;
  w.hTemp[6] = -1;
  says("frost, from an old answer", {"Snow at 15:00, 70%"});
  w.hTemp[6] = 5;
  setTime(at(2026, 12, 23, 15, 0));
  says("begins now", {"Rain soon, 70%"});
  setTime(at(2026, 12, 23, 16, 0));
  says("over", {});
  setTime(at(2026, 12, 23, 14, 59));
  w.cond = CD_RAIN;
  says("raining already", {});
  w.cond = CD_CLEAR;
  f.ms = w.ts + WX_MAX_AGE_MS;
  says("an old forecast", {});
  f.ms = 101000;
  cfg.modules = MOD_ALL & ~(1 << SC_WEATHER);
  says("no weather module", {});
  cfg.modules = MOD_ALL;
  setTime(at(2026, 12, 23, 10, 20));
  w.hRain[6] = 0;
  w.hRain[14] = 90;
  says("more than 12 hours away", {});
  w.hRain[13] = 90;
  says("tonight", {"Rain at 22:00, 90%"});
  w.ts = 0;
  says("no forecast", {});
  w = keep;

  // -- price alerts
  Quote q = f.q[0];  // SPY, 23 December, 734.44 after 728.70: +0.79 %
  PriceAlert a = {};
  PriceHit h = {};
  time_t open = q.start + 7200;
  check(q.today && !priceCheck(a, h, q, open), "nothing set");
  a.above = 734.5f;
  check(!priceCheck(a, h, q, open), "not yet");
  q.price = 734.5f;
  check(priceCheck(a, h, q, open) && h.kind == PH_ABOVE && h.value == 734.5f && !a.above, "above");
  check(!priceCheck(a, h, q, open), "only once");
  a.below = 700;
  q.price = 699;
  check(priceCheck(a, h, q, open) && h.kind == PH_BELOW && !a.below, "below");
  a.move = 3.5f;
  check(!priceCheck(a, h, q, open) && h.kind == PH_BELOW, "a move hides a price nobody has seen");
  h.kind = PH_NONE;
  check(!priceCheck(a, h, q, open), "nor comes after it");
  a.move = 4;
  check(priceCheck(a, h, q, open) && h.kind == PH_MOVE && h.value < -4, "moved %d", (int)(h.value * 100));
  q.price = 690;
  check(!priceCheck(a, h, q, open + 600), "once a day");
  a.move = 5;
  check(priceCheck(a, h, q, open + 700), "a larger one was set");
  a.move = 3;
  check(!priceCheck(a, h, q, open + 800), "a smaller one says nothing new");
  Quote n = q;
  n.start += 86400; n.end += 86400;
  n.today = false;  // before the first trade: still yesterday's move
  check(!priceCheck(a, h, n, n.start + 60) && h.kind == PH_MOVE, "yesterday's move told again");
  n.today = true;
  n.price = 728;
  check(!priceCheck(a, h, n, n.start + 1200) && h.kind == PH_NONE, "the next day takes it away");
  n.price = 800;
  check(priceCheck(a, h, n, n.start + 1300) && h.value > 9, "and it can move again");
  h = {};
  check(!priceCheck(a, h, n, n.end + 7200), "after hours or at the weekend");
  a.above = 750;
  check(priceCheck(a, h, n, n.end + 7200), "a price counts at any time");
  n.ts = 0;
  a.above = 1;
  check(!priceCheck(a, h, n, n.start + 1300), "no price");

  // -- on Home
  demo(at(2026, 12, 24, 15, 10));
  cfg.rainPct = 0;
  hits[0] = {PH_ABOVE, 750, 0, 0};
  hits[2] = {PH_MOVE, -3.14f, 0, 0};
  cfg.dates[0] = dn(1961, 12, 27, DR_YEAR, "Mum's birthday");
  cfg.dates[1] = dn(2026, 12, 25, DR_YEAR, "Christmas Day");
  cfg.dates[2] = dn(2026, 12, 11, DR_WEEK, "Bin day");
  cfg.dates[3] = dn(2026, 12, 26, DR_WEEK, "Not yet");
  cfg.dates[4] = dn(2026, 12, 24, DR_ONCE, "Dinner");
  says("all together", {"SPY above 750.00", "Gold down 3.1%", "Today: Dinner", "Tomorrow: Christmas Day", "Tomorrow: Bin day", "3 days to Mum's birthday"});
  static const char* const N[] = {"note-price", "note-price-down", "note-today", "note-tomorrow", "note-bins", "note-days"};
  for (int i = 0; i < 6; i++) {
    f.ms = 6000 * (6 + i) + 100;
    draw(N[i]);
  }
  check(tap(160, 114) && gUi.mode == MD_CAL && gUi.month == 0 && gUi.day == 27, "a date opens the calendar: %d", gUi.day);
  draw("calendar-day");
  check(tap(28 + 5 * 44, 72 + 3 * 24) && gUi.mode == MD_CAL && gUi.day == 25, "another marked day: %d", gUi.day);
  draw("calendar-day2");
  check(tap(28 + 5 * 44, 72 + 3 * 24) && gUi.mode == MD_SCREENS, "the same again closes it");
  tap(60, 18);
  check(gUi.mode == MD_CAL && !gUi.day, "opens without a day");
  draw("calendar-dates");
  tap(28, 72 + 24);
  check(gUi.mode == MD_SCREENS, "a day without a mark closes it");
  f.ms = 6000 * 6 + 100;
  check(tap(20, 126) && gUi.mode == MD_QUOTE && gUi.sel == 0 && !hits[0].kind, "a price opens its chart and is seen");
  uiGo(SC_HOME);
  says("one less", {"Gold down 3.1%", "Today: Dinner", "Tomorrow: Christmas Day", "Tomorrow: Bin day", "3 days to Mum's birthday"});
  cfg.dateDays = 0;
  cfg.modules = MOD_ALL & ~(1 << SC_MARKETS);
  says("on the day only", {"Today: Dinner"});
  timer.start(f.ms);
  draw("note-timer");
  cfg.modules = 1 << MOD_CALENDAR | 1 << SC_TIMER;
  draw("note-timer-plain");
  timer.cancel();
  cfg.modules = 1 << MOD_CALENDAR;
  f.nextAlarm = 0;
  draw("note-plain");
  int zones = gZoneCount;
  tap(160, 180);
  check(zones == 3 && gUi.mode == MD_CAL && gUi.day == 24, "without cards or bar: %d zones, mode %d, day %d", zones, gUi.mode, gUi.day);
  uiGo(SC_HOME);
  cfg.dateDays = -1;
  says("dates off", {});
  cfg.dateDays = 30;
  cfg.modules = MOD_ALL;
  for (int i = 0; i < MAX_DATES; i++) { cfg.dates[i] = dn(2026, 12, 25, DR_ONCE, ""); strcpy(cfg.dates[i].name, "WWWWWWWWWWWWWWWWWWWW"); }
  notesUpdate(f);
  check(f.nNotes == MAX_NOTES, "too many: %d", f.nNotes);
  setTime(at(2026, 12, 11, 9, 0));
  f.ms = 6100;
  draw("note-long");
  tap(160, 114);
  draw("calendar-day-long");
  uiGo(SC_HOME);
  cfg.dates[0] = dn(2027, 1, 2, DR_ONCE, "Over the year");
  for (int i = 1; i < MAX_DATES; i++) cfg.dates[i].name[0] = 0;
  setTime(at(2026, 12, 24, 9, 0));
  hits[2].kind = 0;
  cfg.rainPct = 0;
  check(tap(160, 114) && gUi.month == 1 && gUi.day == 2, "in the next month: %d, %d", gUi.month, gUi.day);
  uiGo(SC_HOME);
  setTime(0);
  says("no clock", {});
  f.wx = keep;
  return fails;
}

extern "C" int sim_calendar(int now32) {
  // every month of 200 years, against the C library
  for (int i = 0; i < 2400; i++) {
    Month m = monthAt(1970, i);
    struct tm t = {};
    t.tm_year = m.year - 1900; t.tm_mon = m.month; t.tm_mday = m.days; t.tm_hour = 12; t.tm_isdst = -1;
    if (i < 800) {  // as far as a 32-bit clock goes
      time_t last = mktime(&t);
      check(t.tm_mday == m.days && (m.first + m.days - 1) % 7 == t.tm_wday, "%d-%d", m.year, m.month + 1);
      last += 86400;
      localtime_r(&last, &t);
      check(t.tm_mday == 1, "%d-%d has more days", m.year, m.month + 1);
    }
    Month n = monthAt(1970, i + 1);
    check(n.first == (m.first + m.days) % 7, "%d-%d: gap", m.year, m.month + 1);
  }
  Month m = monthAt(2026, -1);
  check(m.year == 2025 && m.month == 11, "month before January");
  demo(now32);
  tap(60, 18);
  check(gUi.mode == MD_CAL && gUi.month == 0, "tap the date");
  draw("calendar");
  taps(2, 284, 20);
  check(gUi.month == 2, "next month");
  draw("calendar-feb");
  tap(160, 20);
  check(gUi.month == 0, "back to this month");
  taps(4, 36, 20);
  check(gUi.month == -4, "month before");
  draw("calendar-6rows");
  taps(3000, 36, 20);
  check(gUi.month == -1200, "a limit");
  draw("calendar-1926");
  tap(160, 120);
  check(gUi.mode == MD_SCREENS && gUi.screen == SC_HOME, "back to Home");
  tap(60, 18);
  check(gUi.month == 0, "opens at this month again");
  tap(26, 222);
  check(gUi.mode == MD_SCREENS && gUi.screen == SC_HOME, "the time goes Home");
  cfg.theme = 5;
  gUi.mode = MD_CAL;
  draw("calendar-paper");
  cfg.theme = 0;
  gUi.mode = MD_SCREENS;
  return fails;
}

extern "C" int sim_timer(int now32) {
  demo(now32);
  uiGo(SC_TIMER);
  // by hand: tap the time, then the arrows. Columns at 191, 240 and 289; up at 55, down at 115
  tap(210, 80);
  check(tap(86, 104) && gUi.manual, "tap the time");
  tap(240, 55); tap(240, 55); tap(289, 115);
  check(timer.setS == 12 * 60 + 59, "arrows: 12:59, not %u", (unsigned)timer.setS);
  tap(289, 55);
  check(timer.setS == 12 * 60, "seconds turn over alone: %u", (unsigned)timer.setS);
  taps(13, 240, 115);
  check(timer.setS == 59 * 60, "minutes turn over alone: %u", (unsigned)timer.setS);
  tap(191, 115);
  check(timer.setS == 23 * 3600 + 59 * 60, "hours turn over: %u", (unsigned)timer.setS);
  tap(289, 115);
  draw("timer-manual-max");
  tap(289, 55);
  taps(2, 191, 55);
  taps(29, 240, 115);
  draw("timer-manual");
  check(timer.setS == 5400, "1:30:00, not %u", (unsigned)timer.setS);
  tap(198, 175);
  check(!gUi.manual && timer.setS == 5400, "back keeps the time");
  tap(86, 104);
  timer.setS = 0;
  tap(272, 175);
  check(timer.state == TM_IDLE && gUi.manual, "00:00 doesn't start");
  taps(2, 289, 55);
  tap(272, 175);
  check(timer.state == TM_RUN && timer.left(f.ms) == 2000 && !gUi.manual, "two seconds, started");
  tap(86, 104);
  tap(240, 55); tap(289, 115);
  check(timer.state == TM_RUN && timer.left(f.ms) == 61000, "arrows while running: %u", (unsigned)timer.left(f.ms));
  taps(2, 240, 115);
  check(timer.left(f.ms) == 1000, "never below a second: %u", (unsigned)timer.left(f.ms));
  taps(30, 191, 55);
  check(timer.left(f.ms) == 23 * 3600000 + 1000, "stays below 24 hours: %u", (unsigned)timer.left(f.ms));
  draw("timer-manual-run");
  tap(272, 175);
  check(timer.state == TM_PAUSE && gUi.manual, "pause");
  draw("timer-manual-pause");
  timer.cancel();
  uiGo(SC_HOME);
  uiGo(SC_TIMER);
  check(!gUi.manual, "leaving ends it");
  return fails;
}

// The same screens with 12-hour clock, Fahrenheit and every theme
extern "C" int sim_variants(int now32) {
  time_t now = now32;
  demo(now);
  cfg.h24 = false;
  cfg.tempF = true;
  cfg.windUnit = WU_MPH;
  char n[32];
  for (int t = 0; t < THEME_COUNT; t++) {
    cfg.theme = t;
    for (int i = 0; i < SC_COUNT; i++) {
      uiGo(i);
      snprintf(n, sizeof(n), "theme%d-%s", t, SCREEN_NAMES[i]);
      draw(n);
    }
  }
  // weather pictures
  uiGo(SC_WEATHER);
  cfg.theme = 0;
  for (int i = 0; i < CD_COUNT; i++) {
    f.wx.cond = i;
    f.wx.day = i % 2 == 0;
    for (int k = 0; k < f.wx.nDays; k++) f.wx.days[k].cond = (i + k) % CD_COUNT;
    snprintf(n, sizeof(n), "cond%d", i);
    draw(n);
  }
  // far north in summer and winter, and the southern half of the world
  uiGo(SC_SKY);
  cfg.lat = 78.2f; cfg.lon = 15.6f;
  setTime(at(2026, 6, 21, 12, 0)); draw("sky-polar-day");
  setTime(at(2026, 12, 21, 12, 0)); draw("sky-polar-night");
  cfg.lat = -33.9f; cfg.lon = 151.2f;
  setTime(at(2026, 10, 16, 3, 0)); draw("sky-south");
  uiGo(SC_HOME);
  setTime(at(2026, 9, 30, 12, 38)); draw("home-long-date");
  for (int k = 0; k < 4; k++) {  // the widest digits, with and without seconds
    cfg.h24 = k & 1;
    cfg.seconds = k & 2;
    setTime(at(2026, 12, 23, cfg.h24 ? 20 : 12, 48) + 48);
    snprintf(n, sizeof(n), "home-clock%d", k);
    draw(n);
    check(textWidth(F98, "00:00") + textWidth(F44, "00") + 6 <= SCR_W - 8, "clock with seconds is too wide");
  }
  cfg.seconds = true;
  cfg.h24 = false;
  // deep frost, in Celsius
  cfg.tempF = false;
  f.wx.cond = CD_CLOUDY;
  f.wx.temp = f.wx.feels = -28.4f;
  for (int k = 0; k < f.wx.nDays; k++) { f.wx.days[k].hi = -21; f.wx.days[k].lo = -34; }
  for (int k = 0; k < f.wx.nHours; k++) f.wx.hTemp[k] = -34 + k / 2;
  draw("home-frost");
  uiGo(SC_WEATHER); draw("weather-frost");
  return fails;
}

extern "C" int sim_checks() { return checks; }
extern "C" int sim_fails() { return fails; }
extern "C" void* sim_alloc(int n) { return malloc(n); }
