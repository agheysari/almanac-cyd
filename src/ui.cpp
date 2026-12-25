#include "ui.h"
#include <WiFi.h>
#include "app.h"
#include "light.h"
#include "net.h"
#include "panel.h"
#include "screens.h"
#include "sound.h"
#include "touch.h"

static const float PI_F = 3.14159265f;
static Frame f;
static Timer sTimer;
static Stopwatch sStop;
static AlarmWatch sWatch;
static uint32_t sLastTouch = 0, sLastRotate = 0, sRingStart = 0, sSaveAt = 0;
static bool sDirty = true, sMask = false;
static char sMissed[20] = "";
static PriceHit sHits[MAX_TICKERS];

static uint32_t tzHash() {
  uint32_t h = 5381;
  for (const char* p = gCfg.tz; *p; p++) h = h * 33 + (uint8_t)*p;
  return h;
}

static bool nightHours() { return f.clockOk && hourIn(f.tm.tm_hour, gCfg.nightFrom, gCfg.nightTo); }

static void refreshFrame() {
  if (gUi.mode == MD_QUOTE && !gCfg.tickers[gUi.sel].symbol[0]) gUi.mode = MD_SCREENS;  // taken off the list
  f.cfg = &gCfg;
  f.timer = &sTimer;
  f.watch = &sStop;
  f.missed = sMissed;
  f.hits = sHits;
  f.ms = millis();
  f.now = time(nullptr);
  f.clockOk = f.now > CLOCK_VALID;
  localtime_r(&f.now, &f.tm);
  f.wifi = WiFi.isConnected();
  f.rssi = WiFi.RSSI();
  if (sMask) {  // a picture for the settings page or the README
    strcpy(f.ip, "192.168.x.x");
    strcpy(f.ssid, "your Wi-Fi");
  } else {
    strlcpy(f.ip, WiFi.localIP().toString().c_str(), sizeof(f.ip));
    strlcpy(f.ssid, WiFi.SSID().c_str(), sizeof(f.ssid));
  }
  if (f.clockOk) {
    f.nextAlarm = gCfg.has(SC_ALARMS) ? alarmNextAny(gCfg.alarms, f.now, nullptr) : 0;
    skyUpdate(f.sky, gCfg, f.now);
  } else f.nextAlarm = 0;
  lockData();
  f.wx = gFeeds.wx;
  memcpy(f.q, gFeeds.q, sizeof(f.q));
  f.wxFailed = gFeeds.wxFailed;
  f.quoteFailed = gFeeds.quoteFailed;
  unlockData();
  notesUpdate(f);
}

static void draw(Canvas& c) { drawFrame(c, f); }

// ---- ringing ----

static void ring(uint8_t kind, const char* label) {
  f.ring = kind;
  strlcpy(f.ringLabel, label && label[0] ? label : "Alarm", sizeof(f.ringLabel));
  sRingStart = millis();
  gUi.mode = MD_RING;
  soundPlay(kind == RK_ALARM ? TUNE_ALARM : TUNE_TIMER);
  sDirty = true;
}

static void stopRing() {
  f.ring = RK_NONE;
  soundPlay(TUNE_OFF);
  gUi.mode = MD_SCREENS;
  sLastTouch = millis();
  sDirty = true;
}

static void saveSoon() { sSaveAt = millis() | 1; }  // several changes in a row are written once

void uiEvent(uint8_t e) {
  switch (e) {
    case EV_SAVE: saveSoon(); break;
    case EV_BRIGHTNESS: saveSoon(); break;
    case EV_STOP: f.snoozeAt = 0; stopRing(); break;
    case EV_SNOOZE: f.snoozeAt = time(nullptr) + gCfg.snoozeMin * 60; stopRing(); break;
    case EV_TIMER_AGAIN: {
      uint32_t keep = sTimer.setS;
      stopRing();
      sTimer.cancel();
      sTimer.setS = 60;
      sTimer.start(millis());
      sTimer.setS = keep;
      break;
    }
    case EV_CALIBRATE: gPending = DO_CALIBRATE; break;
    case EV_WIFI: gPending = DO_WIFI_SETUP; break;
    case EV_REFRESH: netRefresh(true, true); break;
  }
}

static bool sTimerDue = false;  // ended, but not shown yet

// Settings can switch a module off at any moment, also while it is on show or ringing.
static void checkModules() {
  if (!gCfg.has(SC_TIMER)) {
    sTimer.cancel();
    sTimerDue = false;
    if (f.ring == RK_TIMER) stopRing();
    if (sMissed[0] == 'T') sMissed[0] = 0;
  }
  if (!gCfg.has(SC_STOPWATCH)) sStop.reset();
  if (!gCfg.has(SC_ALARMS)) {
    f.snoozeAt = 0;
    sWatch.reset();  // on again: from the next alarm, nothing is made up for
    if (f.ring == RK_ALARM) stopRing();
    if (sMissed[0] == 'M') sMissed[0] = 0;
  }
  uint8_t m = gUi.mode;
  if ((m == MD_SCREENS && !gCfg.has(gUi.screen)) || (m == MD_EDIT && !gCfg.has(SC_ALARMS)) ||
      (m == MD_QUOTE && !gCfg.has(SC_MARKETS)) || (m == MD_CAL && !gCfg.has(MOD_CALENDAR))) {
    uiGo(SC_HOME);
    sDirty = true;
  }
}

static void checkAlarms() {
  time_t now = time(nullptr);
  if (now < CLOCK_VALID) return;
  int i = gCfg.has(SC_ALARMS) ? sWatch.poll(gCfg.alarms, now, tzHash()) : -1;
  if (i >= 0) {
    f.snoozeAt = 0;
    sMissed[0] = 0;
    ring(RK_ALARM, gCfg.alarms[i].label);
    if (!gCfg.alarms[i].days) {  // it was for one time only
      gCfg.alarms[i].on = false;
      saveSoon();
    }
  } else if (f.snoozeAt && now >= f.snoozeAt && f.ring != RK_ALARM) {
    f.snoozeAt = 0;
    char label[17];
    strlcpy(label, f.ringLabel, sizeof(label));  // still the snoozed alarm's
    ring(RK_ALARM, label);
  }
  if (sTimer.done(millis())) sTimerDue = true;
  if (sTimerDue && f.ring != RK_ALARM) {  // an alarm goes first
    sTimerDue = false;
    // keep the label of a snoozed alarm for when it comes back
    char label[17];
    strlcpy(label, f.ringLabel, sizeof(label));
    ring(RK_TIMER, label);
  }
  if (f.ring && millis() - sRingStart > gCfg.ringMin * 60000UL) {
    bool alarm = f.ring == RK_ALARM;
    if (alarm || strncmp(sMissed, "Missed", 6)) {  // a missed alarm matters more than a timer
      struct tm t;
      time_t at = now - gCfg.ringMin * 60;
      localtime_r(&at, &t);
      const char* what = alarm ? "Missed" : "Timer up";
      if (gCfg.h24) snprintf(sMissed, sizeof(sMissed), "%s %02d:%02d", what, t.tm_hour, t.tm_min);
      else snprintf(sMissed, sizeof(sMissed), "%s %d:%02d %s", what, (t.tm_hour + 11) % 12 + 1, t.tm_min, t.tm_hour < 12 ? "am" : "pm");
    }
    stopRing();
    uiGo(SC_HOME);  // where the note about it is
  }
}

// After checkAlarms(), so that something ringing on the hour goes first
static void checkHour() {
  static time_t seen = 0, beeped = 0;
  time_t now = time(nullptr);
  if (now < CLOCK_VALID || now == seen) return;
  seen = now;
  struct tm t;
  localtime_r(&now, &t);
  // a few seconds of room, in case the loop was busy; not twice if the clock is put back a little
  if (t.tm_min || t.tm_sec > 5 || (now >= beeped - 60 && now < beeped + 60)) return;
  beeped = now;
  if (gCfg.hourBeep == HB_OFF || f.ring) return;
  if (gCfg.hourBeep == HB_DAY && hourIn(t.tm_hour, gCfg.nightFrom, gCfg.nightTo)) return;
  soundPlay(TUNE_HOUR);
}

// After the alarms too: the sound is theirs first. The note on Home stays until it is tapped.
static void checkPrices() {
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  time_t now = time(nullptr);
  if (now < CLOCK_VALID) return;
  if (!gCfg.has(SC_MARKETS)) {
    for (PriceHit& h : sHits) h.kind = PH_NONE;
    return;
  }
  bool hit = false;
  lockData();
  for (int i = 0; i < MAX_TICKERS; i++)
    if (gCfg.tickers[i].symbol[0] && priceCheck(gCfg.alerts[i], sHits[i], gFeeds.q[i], now)) {
      hit = true;
      if (sHits[i].kind != PH_MOVE) saveSoon();  // that price has done its work
    }
  unlockData();
  if (!hit) return;
  sDirty = true;
  struct tm t;
  localtime_r(&now, &t);
  if (!f.ring && !hourIn(t.tm_hour, gCfg.nightFrom, gCfg.nightTo)) soundPlay(TUNE_PRICE);
}

// ---- light ----

static float sOwn = 0;  // the screen's own light, as slow to change as the sensor's reading

int uiRoomLight() { return (int)lroundf(roomLight(lightMv(), sOwn) * 100); }

// The brightness for the light in the room. It moves slowly, and small changes don't count.
static uint8_t roomBrightness(int shown) {
  static uint32_t at = 0;
  static float cur = -1, goal = 0;
  static uint8_t b0 = 0, d0 = 0;
  uint32_t now = millis();
  if (cur >= 0 && now - at < 50) return lroundf(cur);
  float k = cur < 0 ? 1 : min((now - at) / 1000.0f, 1.0f);
  at = now;
  sOwn += (shown - sOwn) * k;
  if (!gCfg.autoBright) return lroundf(cur = gCfg.brightness);
  if (!f.ring) {  // the pulsing light would only confuse it
    const float hi = gCfg.brightness, lo = min(gCfg.darkBrightness, gCfg.brightness);
    float want = lo + (hi - lo) * roomLight(lightMv(), sOwn);
    bool set = b0 != gCfg.brightness || d0 != gCfg.darkBrightness;
    const bool end = want == hi || want == lo;  // all the way, not just nearly
    if (set || end || fabsf(want - goal) > 3 + (hi - lo) * 0.06f) goal = want;
    b0 = gCfg.brightness;
    d0 = gCfg.darkBrightness;
  }
  cur += (goal - cur) * k;
  return lroundf(cur);
}

static void lights() {
  bool on = f.ring && (millis() / 300 & 1) && gCfg.led;
  static int last = -1;
  if (on != last) {
    last = on;
    digitalWrite(PIN_LED_R, on ? LOW : HIGH);
    digitalWrite(PIN_LED_G, on ? LOW : HIGH);
  }
  bool dim = nightHours() && gCfg.nightDim;
  static uint8_t shown = 0;
  uint8_t v = roomBrightness(shown);
  if (gUi.mode == MD_INFO) v = gCfg.brightness;  // its buttons are for that one
  if (f.ring == RK_TIMER) {  // a slow pulse; squared, because the eye sees small changes better in the dark
    float p = 0.5f + 0.5f * cosf((millis() - sRingStart) % 1500 * (2 * PI_F / 1500));
    v = 20 + (max<uint8_t>(v, 200) - 20) * p * p;
  } else if (f.ring) v = max<uint8_t>(v, 180);
  else if (gUi.mode == MD_NIGHT || (dim && !gCfg.nightClock && millis() - sLastTouch > 20000)) v = dim ? gCfg.nightBrightness : v;
  else if (dim) v = min<int>(v, max<int>(gCfg.nightBrightness * 3, 60));  // awake, but not dazzling
  panelBacklight(shown = v);
}

// ---- idle ----

static bool watchShown() { return gUi.screen == SC_STOPWATCH && gUi.mode == MD_SCREENS && sStop.run; }

static void idle() {
  uint32_t now = millis(), still = now - sLastTouch;
  if (f.ring) return;
  bool night = nightHours() && gCfg.nightClock;
  if (gUi.mode == MD_NIGHT) {
    if (!night) { gUi.mode = MD_SCREENS; uiGo(SC_HOME); sDirty = true; }
    return;
  }
  // a timer that is running stays in view, and a stopwatch on its own screen
  if (night && still > 20000 && gUi.mode != MD_EDIT && sTimer.state != TM_RUN && !watchShown()) {
    gUi.mode = MD_NIGHT;
    sDirty = true;
    return;
  }
  if (gCfg.idleMode == IDLE_STAY || still < gCfg.idleSec * 1000UL || (gUi.screen == SC_TIMER && sTimer.state != TM_IDLE) || watchShown()) return;
  if (gUi.mode != MD_SCREENS) { gUi.mode = MD_SCREENS; sDirty = true; }
  if (gCfg.idleMode == IDLE_HOME) {
    if (gUi.screen != SC_HOME) uiShow(SC_HOME);
  } else if (now - sLastRotate > max<uint32_t>(gCfg.idleSec, 5) * 1000UL) {
    sLastRotate = now;
    uint16_t turn = gCfg.rotateMask & gCfg.screens();
    uiNext(gCfg, turn ? turn : 1 << SC_HOME);
    gUi.page = gUi.screen == SC_MARKETS ? gUi.page + 1 : gUi.page;
    sDirty = true;
  }
}

// ---- input ----

static void tapAt(int x, int y, bool held) {
  if (gUi.mode == MD_NIGHT) {  // the first touch only wakes it
    if (!held) { uiGo(SC_HOME); sDirty = true; }
    return;
  }
  f.ms = millis();
  f.now = time(nullptr);
  lockData();  // settings may change here
  bool hit = uiTapAt(f, x, y, held);
  unlockData();
  if (hit) sDirty = true;
}

void uiTap(int x, int y) {
  sLastTouch = sLastRotate = millis();
  tapAt(x, y, false);
}

TouchLog gTouches[6];
uint32_t gTouchCount = 0;

void uiTouch(bool down, int x, int y) {
  static bool was = false;
  static uint32_t since = 0, rep = 0, up = 0;
  uint32_t now = millis();
  if (!down) {
    if (was) {
      up = now;
      gTouches[(gTouchCount - 1) % 6].held = min<uint32_t>(now - since, 65000);
    }
    was = false;
    return;
  }
  sLastTouch = sLastRotate = now;
  if (!was) {
    was = true;
    since = rep = now;
    TouchLog l = {now, 0, (int16_t)x, (int16_t)y};
    gTouches[gTouchCount++ % 6] = l;
    if (now - up < 80) return;  // the finger bounced
    tapAt(x, y, false);
  } else if (now - since > 450 && now - rep > (now - since > 2500 ? 40 : 110)) {  // held: repeat, then faster
    rep = now;
    tapAt(x, y, true);
  }
}

void uiButton() {
  sLastTouch = sLastRotate = millis();
  if (f.ring) uiEvent(f.ring == RK_ALARM ? EV_SNOOZE : EV_STOP);
  else if (gUi.mode == MD_NIGHT) uiGo(SC_HOME);
  else uiNext(gCfg, gCfg.screens());
  sDirty = true;
}

void uiTickersMoved(const Ticker* was) {
  PriceHit old[MAX_TICKERS];
  memcpy(old, sHits, sizeof(old));
  memset(sHits, 0, sizeof(sHits));
  for (int i = 0; i < MAX_TICKERS; i++)
    for (int j = 0; gCfg.tickers[i].symbol[0] && j < MAX_TICKERS; j++)
      if (!strcmp(gCfg.tickers[i].symbol, was[j].symbol)) { sHits[i] = old[j]; break; }
  if (gUi.mode != MD_QUOTE) return;
  for (int i = 0; i < MAX_TICKERS; i++)
    if (!strcmp(gCfg.tickers[i].symbol, was[gUi.sel].symbol)) { gUi.sel = i; return; }
  gUi.mode = MD_SCREENS;
}

void uiShow(uint8_t screen) {
  if (f.ring) return;
  uiGo(screen);
  sDirty = true;
}
void uiRedraw() { sDirty = true; }
const char* uiScreenName() {
  static const char* const M[] = {"", "Chart", "Edit alarm", "Settings", "Ringing", "Night clock", "Calendar"};
  return gUi.mode == MD_SCREENS ? SCREEN_NAMES[gUi.screen] : M[gUi.mode];
}
time_t uiNextAlarm() { return f.snoozeAt ? f.snoozeAt : f.nextAlarm; }
int uiTimerLeft() { return sTimer.state == TM_IDLE ? -1 : (int)(sTimer.left(millis()) / 1000); }
int uiStopwatch() { return sStop.run ? (int)(sStop.time(millis()) / 1000) : -1; }
const char* uiNote(int i) { return i < f.nNotes ? f.notes[i].text : nullptr; }
bool uiRinging() { return f.ring != RK_NONE; }

// ---- main ----

void uiBegin() {
  sTimer.setS = gCfg.presets[0] * 60;
  sLastTouch = millis();
}

void uiSaveNow() {
  if (!sSaveAt) return;
  sSaveAt = 0;
  storeSave();
}

void uiLoop() {
  static time_t lastSec = 0;
  static uint32_t lastFrame = 0, lastTenth = 0;
  checkModules();
  checkAlarms();
  checkHour();
  checkPrices();
  idle();
  if (sSaveAt && millis() - sSaveAt > 1500) uiSaveNow();
  time_t now = time(nullptr);
  // once a second, on the second; the bell and the timer ring move faster
  if (f.ring == RK_TIMER) now = (millis() - sTimer.endMs) / 1000;  // drawing once per counted second keeps the pulse smooth
  bool lively = f.ring == RK_ALARM || (gUi.screen == SC_TIMER && gUi.mode == MD_SCREENS && sTimer.state == TM_RUN);
  uint32_t tenth = sStop.time(millis()) / 100;
  if (sStop.run && tenth >= SW_MAX_MS / 100) sStop.toggle(millis());  // days later: nobody is waiting for it
  if (sDirty || now != lastSec || (lively && millis() - lastFrame >= 125) || (watchShown() && tenth != lastTenth)) {
    lastTenth = tenth;
    sDirty = false;
    lastSec = now;
    lastFrame = millis();
    refreshFrame();
    panelDraw(draw);
  }
  lights();  // after the first picture, so the start doesn't flash
}

void uiCapture(void (*out)(const uint8_t*, size_t)) {
  sMask = true;
  refreshFrame();
  sMask = false;
  panelCapture(draw, out);
  sDirty = true;
}

static const char* sTitle;
static const char* sLines[5];
void uiMessage(const char* title, const char* a, const char* b, const char* c, const char* d, const char* e) {
  sTitle = title;
  sLines[0] = a; sLines[1] = b; sLines[2] = c; sLines[3] = d; sLines[4] = e;
  panelDraw([](Canvas& cv) { drawMessage(cv, gCfg.theme, sTitle, sLines, 5, 1); });
  panelBacklight(max<uint8_t>(gCfg.brightness, 60));
  sDirty = true;
}

// ---- touch calibration ----

static int sCrossX, sCrossY, sStep;
static void drawCross(Canvas& c) {
  static const char* const L[] = {"Press and hold the cross.", nullptr, "Use a stylus or a fingernail."};
  drawMessage(c, gCfg.theme, sStep ? "Second corner" : "Touch calibration", L, 3, -1);
  Col k = rgb(THEMES[gCfg.theme].acc);
  c.line(sCrossX - 12, sCrossY, sCrossX + 12, sCrossY, 2, k);
  c.line(sCrossX, sCrossY - 12, sCrossX, sCrossY + 12, 2, k);
  c.ring(sCrossX, sCrossY, 7, 2, k);
}

static void waitRelease(void (*idle)()) {
  int a, b;
  for (uint32_t t0 = millis(); touchRaw(a, b) && millis() - t0 < 5000;) { idle(); delay(10); }
}

bool uiCalibrate(void (*idle)()) {
  const int X[2] = {20, 300}, Y[2] = {20, 220};
  float rx[2], ry[2];
  for (sStep = 0; sStep < 2; sStep++) {
    sCrossX = X[sStep];
    sCrossY = Y[sStep];
    panelDraw(drawCross);
    waitRelease(idle);
    long sx = 0, sy = 0;
    int n = 0, a, b;
    for (uint32_t t0 = millis(); n < 16 && millis() - t0 < 30000;) {
      if (touchRaw(a, b)) { sx += a; sy += b; n++; delay(15); }
      else { n = 0; sx = sy = 0; idle(); delay(10); }
    }
    if (n < 16) {
      uiMessage("Calibration", "No touch for 30 seconds.", "Nothing changed");
      delay(1500);
      return false;
    }
    rx[sStep] = sx / 16.0f;
    ry[sStep] = sy / 16.0f;
    uiMessage("Calibration", sStep ? "Done." : "Got it.", "Let go");
    waitRelease(idle);
    delay(300);
  }
  // the stored values are for a screen that isn't turned
  auto ux = [](int x) { return gCfg.flip ? 319 - x : x; };
  auto uy = [](int y) { return gCfg.flip ? 239 - y : y; };
  float kx = (rx[1] - rx[0]) / (ux(X[1]) - ux(X[0])), ky = (ry[1] - ry[0]) / (uy(Y[1]) - uy(Y[0]));
  if (fabsf(kx) < 2 || fabsf(ky) < 2) {
    uiMessage("Calibration", "Those readings can't be right.", "Nothing changed");
    delay(2000);
    return false;
  }
  gCfg.calX0 = lroundf(rx[0] - ux(X[0]) * kx);
  gCfg.calX1 = lroundf(rx[0] + (320 - ux(X[0])) * kx);
  gCfg.calY0 = lroundf(ry[0] - uy(Y[0]) * ky);
  gCfg.calY1 = lroundf(ry[0] + (240 - uy(Y[0])) * ky);
  storeSave();
  uiMessage("Calibration", nullptr, "Saved");
  delay(900);
  sLastTouch = millis();
  return true;
}
