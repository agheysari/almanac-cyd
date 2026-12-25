// Tests src/ui.cpp: alarms, snooze, timer, idle and night behaviour, touch.
// The clock, the touch screen, the speaker and the backlight are pretended.
#define uiEvent devEvent  // sim_main.cpp has its own and passes events on
#include "../../src/ui.cpp"

void check(bool ok, const char* fmt, ...);
void fillTickers(Settings& s);
extern "C" void host_frame(const char*, const uint16_t*);
extern bool gDevice;

static uint32_t sMs = 1000;
static time_t sBase = 0;  // clock at millis() 0
static int sTune = 0, sLight = 0, sSaves = 0, sFetches = 0, sLocks = 0, sLed = 1;
static DrawFn sLast = nullptr;
static bool sDown = false;
static int sRawX = 0, sRawY = 0;

WiFiStub WiFi;
Settings gCfg;
Feeds gFeeds;
SemaphoreHandle_t gLock;
volatile uint8_t gPending = 0;
uint32_t millis() { return sMs; }
void delay(uint32_t ms) { sMs += ms; }
extern "C" time_t time(time_t* t) { time_t v = sBase ? sBase + sMs / 1000 : 0; if (t) *t = v; return v; }
void digitalWrite(int, int v) { sLed = v; }
void xSemaphoreTake(int, int) { check(++sLocks == 1, "lock taken twice"); }
void xSemaphoreGive(int) { sLocks--; }
bool storeSave() { sSaves++; return true; }
void netRefresh(bool, bool) { sFetches++; }
void soundPlay(uint8_t t) { sTune = t; }
void panelBacklight(uint8_t v) { sLight = v; }
static int sDraws = 0;
void panelDraw(DrawFn fn) { sLast = fn; sDraws++; }
void panelCapture(DrawFn, void (*)(const uint8_t*, size_t)) {}
// The light sensor: what falls on it from the room and from the screen
static float sRoomG = 50, sOwnG = 0.0047f;
int lightMv() { return max(142.0f, 3300 / (sRoomG + sOwnG * sLight + 2)); }
bool touchRaw(int& x, int& y) { x = sRawX; y = sRawY; return sDown; }

static void snap(const char* name) {
  static uint16_t px[SCR_W * SCR_H];
  Canvas c = {px, 0, SCR_H};
  sLast(c);
  host_frame(name, px);
}
// The touch zones are registered while drawing, and panelDraw() above doesn't.
static void snapZones() {
  static uint16_t px[SCR_W];
  Canvas c = {px, 0, 1};
  if (sLast) sLast(c);
}
static void run(float s) {
  for (uint32_t end = sMs + (uint32_t)(s * 1000); (int32_t)(sMs - end) < 0; sMs += 50) {
    uiTouch(false, 0, 0);
    uiLoop();
  }
}
static void press(int x, int y, float s = 0.1f) {
  snapZones();
  for (uint32_t end = sMs + (uint32_t)(s * 1000); (int32_t)(sMs - end) < 0; sMs += 10) {
    uiTouch(true, x, y);
    uiLoop();
  }
  run(0.1f);
}
static void clockTo(int h, int m, int s, int day = 24) {
  struct tm t = {};
  t.tm_year = 126; t.tm_mon = 11; t.tm_mday = day;  // 24 December 2026 is a Thursday
  t.tm_hour = h; t.tm_min = m; t.tm_sec = s; t.tm_isdst = -1;
  sBase = mktime(&t) - sMs / 1000;
}
static void setAlarm(int i, int h, int m, uint8_t days, const char* label) {
  Alarm& a = gCfg.alarms[i];
  a.hour = h; a.minute = m; a.days = days; a.on = a.used = true;
  strlcpy(a.label, label, sizeof(a.label));
}

extern "C" void sim_device() {
  gDevice = true;
  gUi = Ui();
  configDefaults(gCfg);
  fillTickers(gCfg);
  strcpy(gCfg.tz, "EST5EDT,M3.2.0,M11.1.0");
  gCfg.nightClock = gCfg.nightDim = false;
  uiBegin();
  run(2);
  check(!f.clockOk && f.nextAlarm == 0, "clock not set at the start");

  // alarm, snooze, stop
  setAlarm(0, 7, 0, 0x3E, "Work");
  clockTo(6, 59, 50);
  run(5);
  check(!uiRinging() && uiNextAlarm() - time(nullptr) <= 5, "next alarm");
  run(7);
  check(uiRinging() && sTune == TUNE_ALARM && gUi.mode == MD_RING && sLight >= 180 && !strcmp(f.ringLabel, "Work"), "rings at 7:00");
  time_t t0 = time(nullptr);
  press(90, 200);
  check(!uiRinging() && sTune == TUNE_OFF && gUi.mode == MD_SCREENS && labs(uiNextAlarm() - t0 - 540) <= 1, "snooze");
  run(530);
  check(!uiRinging(), "still snoozing");
  run(12);
  check(uiRinging() && !strcmp(f.ringLabel, "Work"), "rings again after the snooze");
  press(250, 200);
  check(!uiRinging() && !f.snoozeAt, "stop");
  run(700);
  check(!uiRinging(), "stays quiet");
  check(sLed == HIGH, "LED off again");

  // nobody stops it
  clockTo(6, 59, 58, 25);
  run(5);
  check(uiRinging(), "rings on Friday");
  run(590);
  check(uiRinging(), "still ringing after 9:50");
  run(20);
  check(!uiRinging() && sTune == TUNE_OFF && !strcmp(sMissed, "Missed 07:00"), "missed: %s", sMissed);
  snap("home-missed");

  // once, then off; and it is saved
  setAlarm(1, 12, 0, 0, "");
  clockTo(11, 59, 58);
  sSaves = 0;
  run(5);
  check(uiRinging() && !gCfg.alarms[1].on && sSaves == 1 && !strcmp(f.ringLabel, "Alarm"), "one-time alarm");
  uiButton();
  check(!uiRinging() && f.snoozeAt, "BOOT snoozes");
  run(545);
  check(uiRinging(), "one-time alarm comes back after the snooze");
  press(250, 200);

  // timer
  uiGo(SC_TIMER);
  run(1);
  press(200, 30);  // 3 min
  check(sTimer.setS == 180, "preset %u", (unsigned)sTimer.setS);
  press(280, 128);
  check(sTimer.setS == 240, "one tap on + is one minute: %u", (unsigned)sTimer.setS);
  press(280, 128, 2);
  check(sTimer.setS >= 240 + 60 * 8 && sTimer.setS <= 240 + 60 * 20, "holding + repeats: %u", (unsigned)sTimer.setS);
  sTimer.setS = 180;
  press(240, 176);
  check(sTimer.state == TM_RUN, "start");
  run(178);
  check(!uiRinging() && gUi.screen == SC_TIMER, "a running timer stays in view");
  run(4);
  check(uiRinging() && sTune == TUNE_TIMER, "timer rings");
  int lo = 255, hi = 0, step = 0, was = -1, frames = sDraws;
  for (int i = 0; i < 300; i++) {  // 3 seconds in steps of 10 ms
    uiLoop();
    sMs += 10;
    lo = min(lo, sLight); hi = max(hi, sLight);
    if (was >= 0) step = max(step, abs(sLight - was));
    was = sLight;
  }
  check(lo <= 22 && hi >= 198 && step <= 8, "backlight pulses smoothly: %d to %d, steps of %d", lo, hi, step);
  check(sDraws - frames <= 4, "drawn once a second: %d", sDraws - frames);
  press(90, 200);
  check(!uiRinging() && sTimer.state == TM_RUN && sTimer.setS == 180 && sTimer.left(sMs) > 58000, "one more minute");
  run(61);
  check(uiRinging(), "rings again");
  press(250, 200);
  check(sTimer.state == TM_IDLE, "timer over");

  // a timer nobody stops leaves a note on Home
  sMissed[0] = 0;
  gCfg.idleMode = IDLE_STAY;
  clockTo(13, 0, 0);
  sTimer.setS = 60;
  sTimer.start(sMs);
  run(62);
  check(uiRinging(), "short timer rings");
  run(610);
  check(!uiRinging() && gUi.screen == SC_HOME && !strcmp(sMissed, "Timer up 13:01"), "note about the timer: %s", sMissed);
  snap("home-timer-up");
  gCfg.idleMode = IDLE_HOME;

  // the timer ends while an alarm rings
  setAlarm(2, 15, 0, 0, "Tea");
  clockTo(14, 59, 30);
  run(1);
  sTimer.setS = 60;
  sTimer.start(sMs);
  run(65);
  check(f.ring == RK_ALARM, "the alarm goes first");
  press(250, 200);
  run(0.3f);
  check(f.ring == RK_TIMER && sTune == TUNE_TIMER, "then the timer");
  press(250, 200);

  // a finger that bounces, and the BOOT button
  uiGo(SC_TIMER);
  run(1);
  snapZones();
  uint32_t before = sTimer.setS;
  for (int i = 0; i < 3; i++) { uiTouch(true, 280, 128); sMs += 10; uiTouch(false, 0, 0); sMs += 20; }
  check(sTimer.setS == before + 60, "bounce counted once: %u", (unsigned)(sTimer.setS - before));
  run(0.5f);
  uiButton();
  check(gUi.screen == SC_STOPWATCH, "BOOT shows the next screen");

  // idle
  run(58);
  check(gUi.screen == SC_STOPWATCH, "not idle yet");
  run(4);
  check(gUi.screen == SC_HOME, "back to Home");
  gCfg.idleMode = IDLE_ROTATE;
  gCfg.idleSec = 10;
  gCfg.rotateMask = 1 << SC_HOME | 1 << SC_MARKETS;
  int seen = 0, pages = 0;
  for (int i = 0; i < 60; i++) { run(1); seen |= 1 << gUi.screen; if (gUi.screen == SC_MARKETS) { snapZones(); pages |= 1 << gUi.page; } }
  check(seen == gCfg.rotateMask && pages == 3, "takes turns: %x, pages %x", seen, pages);
  gCfg.idleMode = IDLE_STAY;
  uiGo(SC_SKY);
  run(300);
  check(gUi.screen == SC_SKY, "stays");

  // night
  gCfg.nightClock = gCfg.nightDim = true;
  clockTo(21, 59, 0);
  run(50);
  check(gUi.mode == MD_SCREENS && sLight == gCfg.brightness, "evening");
  run(15);
  check(gUi.mode == MD_NIGHT && sLight == gCfg.nightBrightness, "night clock: mode %d light %d", gUi.mode, sLight);
  press(130, 225);  // the timer icon is there on the other screens
  check(gUi.mode == MD_SCREENS && gUi.screen == SC_HOME && sLight > gCfg.nightBrightness, "first touch only wakes");
  run(25);
  check(gUi.mode == MD_NIGHT, "sleeps again");
  setAlarm(3, 6, 0, 0x7F, "Early");
  clockTo(5, 59, 58);
  run(4);
  check(uiRinging() && sLight >= 180, "bright when it rings at night");
  press(250, 200);
  gUi.mode = MD_NIGHT;
  clockTo(7, 0, 30, 27);  // Sunday, no alarm at 7
  run(1);
  check(gUi.mode == MD_SCREENS && gUi.screen == SC_HOME, "morning");
  gCfg.nightClock = false;
  clockTo(23, 0, 0);
  run(25);
  check(gUi.mode == MD_SCREENS && sLight == gCfg.nightBrightness, "dimmed without the night clock");

  // the ticker on show is taken off the list
  uiGo(SC_MARKETS);
  run(1);
  snapZones();
  press(100, 60);
  check(gUi.mode == MD_QUOTE, "chart");
  memset(&gCfg.tickers[gUi.sel], 0, sizeof(Ticker));
  run(1);
  check(gUi.mode == MD_SCREENS, "chart closes");

  // the stopwatch: drawn at every tenth on its screen, once a second elsewhere, and it stays in view
  gCfg.nightClock = gCfg.nightDim = false;
  gCfg.idleMode = IDLE_HOME;
  gCfg.idleSec = 60;
  clockTo(15, 0, 30);
  uiGo(SC_STOPWATCH);
  run(1);
  press(160, 176);
  check(uiStopwatch() == 0, "stopwatch runs");
  int d0 = sDraws;
  for (int i = 0; i < 1000; i++) { uiLoop(); sMs += 10; }
  check(sDraws - d0 >= 99 && sDraws - d0 <= 112, "ten pictures a second: %d in 10 s", sDraws - d0);
  run(300);
  check(gUi.screen == SC_STOPWATCH && uiStopwatch() >= 310, "stays in view, %d s", uiStopwatch());
  gCfg.nightClock = true;
  clockTo(23, 0, 0);
  run(60);
  check(gUi.mode == MD_SCREENS, "at night too");
  uiGo(SC_HOME);
  d0 = sDraws;
  run(10);
  check(sDraws - d0 <= 12, "once a second on Home: %d", sDraws - d0);
  run(20);
  check(gUi.mode == MD_NIGHT && uiStopwatch() > 0, "elsewhere the night clock comes, and it runs on");
  gCfg.nightClock = false;
  clockTo(16, 0, 0);
  uiGo(SC_STOPWATCH);
  run(1);
  press(240, 176);
  check(uiStopwatch() < 0 && sStop.time(sMs) > 390000, "stopped");
  run(62);
  check(gUi.screen == SC_HOME && sStop.time(sMs) > 390000, "then back to Home, the time is kept");
  sStop.toggle(sMs);
  gCfg.modules = MOD_ALL & ~(1 << SC_STOPWATCH);
  run(1);
  check(uiStopwatch() < 0 && !sStop.time(sMs), "ends with its module");
  gCfg.modules = MOD_ALL;
  gCfg.idleMode = IDLE_STAY;

  // settings: Wi-Fi setup and calibration are left to the main loop
  gPending = DO_NOTHING;
  uiEvent(EV_WIFI);
  check(gPending == DO_WIFI_SETUP, "Wi-Fi setup");
  sSaves = 0;
  uiEvent(EV_BRIGHTNESS);
  uiSaveNow();
  uiSaveNow();
  check(sSaves == 1, "saved at once, and only once");

  uiMessage("Wi-Fi setup", "On your phone, join this Wi-Fi network:", FW_NAME "-A1B2", "Then pick your Wi-Fi. If no page opens, go to",
            "http://192.168.4.1", "Tap here to go back");
  snap("message-wifi");
  for (int flip = 0; flip < 2; flip++) {
    gCfg.flip = flip;
    // a panel whose raw values run 300..3600 across and 3700..400 down
    check(uiCalibrate([]() {
      // presses on the cross when nothing is pressed, lets go once it has been seen
      static int n = 0;
      if (++n < 20) return;
      n = 0;
      int x = gCfg.flip ? 319 - sCrossX : sCrossX, y = gCfg.flip ? 239 - sCrossY : sCrossY;
      sRawX = 300 + x * 3300 / 320;
      sRawY = 3700 - y * 3300 / 240;
      if (!sDown && sStep == 0) snap("message-calibrate");
      sDown = !sDown;
    }), "calibration %d", flip);
    check(abs(gCfg.calX0 - 300) < 15 && abs(gCfg.calX1 - 3600) < 15 && abs(gCfg.calY0 - 3700) < 20 && abs(gCfg.calY1 - 400) < 20,
          "calibration %d: %d %d %d %d", flip, gCfg.calX0, gCfg.calX1, gCfg.calY0, gCfg.calY1);
  }
  gDevice = false;
}

// Modules switched off while they are in use
extern "C" void sim_off() {
  gDevice = true;
  configDefaults(gCfg);
  gCfg.nightClock = gCfg.nightDim = false;
  gCfg.idleMode = IDLE_STAY;
  sMissed[0] = 0;
  const uint16_t NO_ALARM = MOD_ALL & ~(1 << SC_ALARMS), NO_TIMER = MOD_ALL & ~(1 << SC_TIMER);
  setAlarm(0, 7, 0, 0x7F, "Work");
  clockTo(6, 59, 50);
  gCfg.modules = NO_ALARM;
  run(20);
  check(!uiRinging() && !uiNextAlarm() && gCfg.alarms[0].on, "alarms off: silent, and kept");
  gCfg.modules = MOD_ALL;
  run(5);
  check(!uiRinging() && uiNextAlarm() - time(nullptr) > 86000, "on again: not for the time that has passed");
  clockTo(6, 59, 58, 25);
  run(4);
  check(uiRinging(), "rings again the next day");
  gCfg.modules = NO_ALARM;
  run(0.2f);
  check(!uiRinging() && sTune == TUNE_OFF, "switched off while it rings");
  gCfg.modules = MOD_ALL;
  run(1);
  clockTo(6, 59, 58, 26);
  run(4);
  press(90, 200);
  check(f.snoozeAt, "snoozed");
  gCfg.modules = NO_ALARM;
  run(600);
  check(!uiRinging() && !f.snoozeAt, "a snooze ends too");
  gCfg.modules = MOD_ALL;
  gUi.screen = SC_ALARMS;
  gUi.mode = MD_EDIT;
  gCfg.modules = NO_ALARM;
  run(0.2f);
  check(gUi.mode == MD_SCREENS && gUi.screen == SC_HOME, "leaves the alarm editor");

  sTimer.setS = 60;
  sTimer.start(sMs);
  uiGo(SC_TIMER);
  gCfg.modules = NO_TIMER;
  run(70);
  check(!uiRinging() && uiTimerLeft() < 0 && gUi.screen == SC_HOME, "timer off");
  gCfg.modules = MOD_ALL;
  sTimer.start(sMs);
  run(62);
  check(f.ring == RK_TIMER, "timer on");
  gCfg.modules = NO_TIMER;
  run(0.2f);
  check(!uiRinging(), "switched off while it rings");
  gCfg.modules = MOD_ALL;
  run(5);
  check(!uiRinging() && uiTimerLeft() < 0, "stays off");
  strcpy(sMissed, "Timer up 13:01");
  uiGo(SC_HOME);
  gCfg.modules = NO_ALARM;
  run(1);
  check(sMissed[0] == 'T', "the timer's note stays without alarms");
  press(230, 15);
  check(gUi.screen == SC_TIMER && !sMissed[0], "and leads to the timer: %d", gUi.screen);

  uiGo(SC_HOME);
  gUi.mode = MD_CAL;
  gCfg.modules = 0;
  run(0.2f);
  check(gUi.mode == MD_SCREENS, "calendar off");
  uiButton();
  check(gUi.screen == SC_HOME, "BOOT has nowhere to go");
  gCfg.idleMode = IDLE_ROTATE;
  gCfg.idleSec = 5;
  gCfg.rotateMask = 1 << SC_WEATHER | 1 << SC_SKY;
  run(20);
  check(gUi.screen == SC_HOME, "nothing to take turns with");
  gCfg.modules = 1 << SC_SKY;
  run(20);
  check(gUi.screen == SC_SKY, "only the ones that are on");
  gDevice = false;
}

// Runs from just before the hour and counts the beeps
static int hour(int h, float s = 20) {
  clockTo(h ? h - 1 : 23, 59, 50);
  if (!uiRinging()) sTune = TUNE_OFF;
  int n = 0;
  for (int i = 0; i < s * 5; i++) {
    run(0.2f);
    if (sTune == TUNE_HOUR) { n++; sTune = TUNE_OFF; }
  }
  return n;
}

// The beep on the hour
extern "C" void sim_hour() {
  gDevice = true;
  configDefaults(gCfg);
  gCfg.nightClock = gCfg.nightDim = false;
  check(gCfg.hourBeep == HB_OFF && hour(10) == 0, "off at first");
  gCfg.hourBeep = HB_DAY;
  check(hour(11) == 1, "once at 11:00");
  check(hour(21) == 1 && hour(22) == 0 && hour(0) == 0 && hour(6) == 0 && hour(7) == 1, "by day only, 7:00 to 21:00");
  gCfg.hourBeep = HB_ALWAYS;
  check(hour(22) == 1 && hour(0) == 1 && hour(3) == 1, "day and night");
  clockTo(10, 0, 30);
  run(1);
  sTune = TUNE_OFF;
  run(60);
  check(sTune == TUNE_OFF, "not in the middle of the hour");
  hour(12, 11);
  sBase -= 3;  // the network puts the clock back across the hour
  sTune = TUNE_OFF;
  run(10);
  check(sTune == TUNE_OFF, "not twice when the clock is put back");
  setAlarm(0, 13, 0, 0x7F, "Lunch");
  check(hour(13) == 0 && uiRinging() && sTune == TUNE_ALARM, "an alarm on the hour goes first");
  press(250, 200);
  memset(gCfg.alarms, 0, sizeof(gCfg.alarms));
  // half an hour off, as in India: on the local hour
  setenv("TZ", "IST-5:30", 1);
  tzset();
  check(hour(15) == 1, "in a zone with half hours");
  setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
  tzset();
  gDevice = false;
}

// Price alerts: sound, quiet hours, saving, and a list that changes
extern "C" void sim_prices() {
  gDevice = true;
  configDefaults(gCfg);
  gCfg.nightClock = gCfg.nightDim = false;
  uiGo(SC_HOME);
  clockTo(11, 0, 10);
  time_t now = time(nullptr);
  Quote& q = gFeeds.q[0];
  for (Quote& x : gFeeds.q) x.ts = 0;
  q.ts = 1; q.price = 700; q.prev = 698; q.start = now - 5400; q.end = now + 18000; q.today = true;
  sTune = TUNE_OFF;
  sSaves = 0;
  gCfg.alerts[0] = {701, 0, 2};
  run(5);
  check(sTune == TUNE_OFF && !uiNote(0), "nothing yet");
  q.price = 701.5f;
  run(3);
  check(sTune == TUNE_PRICE && uiNote(0) && !strcmp(uiNote(0), "SPY above 701.00") && !gCfg.alerts[0].above, "a price is reached: %s", uiNote(0));
  check(sSaves == 1, "and saved as done: %d", sSaves);
  sTune = TUNE_OFF;
  run(60);
  check(sTune == TUNE_OFF && uiNote(0), "sounds once, stays on Home");
  Ticker was[MAX_TICKERS];  // it moves down in the list
  memcpy(was, gCfg.tickers, sizeof(was));
  std::swap(gCfg.tickers[0], gCfg.tickers[2]);
  uiTickersMoved(was);
  run(1);
  check(uiNote(0) && !strcmp(uiNote(0), "SPY above 701.00") && sHits[2].kind && !sHits[0].kind, "moves with its symbol");
  memcpy(gCfg.tickers, was, sizeof(was));
  Ticker other[MAX_TICKERS];
  memcpy(other, was, sizeof(was));
  std::swap(other[0], other[2]);
  uiTickersMoved(other);
  run(1);
  uiGo(SC_HOME);
  press(160, 114);
  check(gUi.mode == MD_QUOTE && gUi.sel == 0 && !uiNote(0), "a tap opens the chart");
  uiGo(SC_HOME);
  // at night: no sound, but it is there in the morning
  clockTo(23, 0, 10);
  q.price = 720;  // +3.2 %
  q.start = time(nullptr) - 3600; q.end = q.start + 86000;
  sTune = TUNE_OFF;
  sSaves = 0;
  run(5);
  check(sTune == TUNE_OFF && uiNote(0) && !strcmp(uiNote(0), "SPY up 3.2%") && !sSaves, "quiet at night: %s", uiNote(0));
  clockTo(8, 0, 10, 25);
  run(5);
  check(uiNote(0) && sTune == TUNE_OFF, "still there in the morning");
  // while an alarm rings the sound is the alarm's
  setAlarm(0, 9, 0, 0, "Up");
  clockTo(8, 59, 58, 25);
  run(4);
  check(uiRinging(), "alarm");
  gCfg.alerts[0].below = 730;
  run(3);
  check(sTune == TUNE_ALARM && sHits[0].kind == PH_BELOW, "the alarm keeps its sound");
  press(250, 200);
  gCfg.modules = MOD_ALL & ~(1 << SC_MARKETS);
  run(3);
  check(!uiNote(0), "gone with the module");
  gCfg.modules = MOD_ALL;
  q.ts = 0;
  gDevice = false;
}

// Brightness that follows the room, with the screen's own light falling on the sensor
extern "C" void sim_light() {
  gDevice = true;
  configDefaults(gCfg);
  gCfg.nightClock = gCfg.nightDim = false;
  gCfg.idleMode = IDLE_STAY;
  uiGo(SC_HOME);
  clockTo(12, 0, 30);
  sRoomG = 0;
  run(5);
  check(sLight == gCfg.brightness, "off: always the same");
  gCfg.autoBright = true;
  int last = 0;
  // boards differ in how much of their own light they see; rooms from pitch dark to sunny
  for (float own : {0.003f, 0.0047f, 0.0055f, 0.008f}) {
    sOwnG = own;
    last = 0;
    for (float g : {0.0f, 0.1f, 0.65f, 2.0f, 5.0f, 15.0f, 100.0f}) {
      sRoomG = g;
      run(20);
      int lo = 255, hi = 0;
      for (int i = 0; i < 20; i++) { run(1); lo = min(lo, sLight); hi = max(hi, sLight); }
      check(hi - lo <= 1, "own %d, room %d: goes up and down, %d to %d", (int)(own * 10000), (int)(g * 100), lo, hi);
      check(hi >= last, "own %d: darker in a lighter room, %d after %d", (int)(own * 10000), hi, last);
      if (g == 0) check(hi <= 40 + 70, "own %d: %d in the dark", (int)(own * 10000), hi);
      if (g == 0 && own < 0.0055f) check(hi == 40, "own %d: %d in the dark", (int)(own * 10000), hi);
      if (g >= 15) check(hi == gCfg.brightness, "full in a lit room: %d", hi);
      last = hi;
    }
    for (float g : {2.0f, 0.0f}) { sRoomG = g; run(20); }
    check(own > 0.0055f || sLight == 40, "own %d: dark again: %d", (int)(own * 10000), sLight);
  }
  sOwnG = 0.0047f;
  sRoomG = 100;
  run(10);
  int step = 0, was = sLight, n = 0;
  sRoomG = 0;
  for (; n < 1000 && sLight != 40; n++) {  // the light goes out
    run(0.05f);
    step = max(step, abs(sLight - was));
    was = sLight;
  }
  check(step <= 10 && n > 20 && n < 200, "no jumps: %d, after %d steps", step, n);
  gCfg.brightness = 120;
  gCfg.darkBrightness = 200;
  run(10);
  check(sLight == 120, "never brighter than in a lit room: %d", sLight);
  gCfg.darkBrightness = 20;
  gUi.mode = MD_INFO;
  run(1);
  check(sLight == 120, "the settings screen shows what is set");
  gUi.mode = MD_SCREENS;
  gCfg.nightDim = gCfg.nightClock = true;
  clockTo(23, 0, 0);
  run(30);
  check(gUi.mode == MD_NIGHT && sLight == gCfg.nightBrightness, "the night goes first: %d", sLight);
  gUi.mode = MD_SCREENS;
  gCfg.autoBright = false;
  gDevice = false;
}
