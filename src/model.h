// Settings, data and small rules shared by the whole firmware. No hardware in here.
#pragma once
#include <stdint.h>
#include <time.h>

#define FW_NAME    "Almanac"
#define FW_VERSION "1.7.0"

#define MAX_ALARMS  5
#define MAX_TICKERS 8
#define SPARK_MAX   48   // points kept per price chart
#define CLOCK_VALID 1700000000  // the clock has been set if time() is past this

enum ScreenId : uint8_t { SC_HOME = 0, SC_WEATHER, SC_SKY, SC_TIMER, SC_ALARMS, SC_MARKETS, SC_COUNT };
// Parts that can be switched off: a screen's own bit, and one more for the calendar. Home is always there.
#define MOD_CALENDAR SC_COUNT
#define HOME_CARDS   3    // weather, sun or moon, markets
#define MOD_ALL      (((1 << (SC_COUNT + 1)) - 1) & ~(1 << SC_HOME))
enum WindUnit : uint8_t { WU_KMH = 0, WU_MPH, WU_KT, WU_MS, WU_COUNT };
enum HourBeep : uint8_t { HB_OFF = 0, HB_DAY, HB_ALWAYS, HB_COUNT };  // HB_DAY: not in the night hours
enum IdleMode : uint8_t { IDLE_STAY = 0, IDLE_HOME, IDLE_ROTATE, IDLE_COUNT };

struct Alarm {
  uint8_t hour, minute;
  uint8_t days;     // bit 0 = Sunday ... bit 6 = Saturday; 0 = once
  bool on, used;    // used = this slot holds an alarm
  char label[17];
};

struct Ticker {
  char symbol[16];  // as on Yahoo Finance, empty = unused
  char name[13];    // shown on screen, empty = the symbol
};

struct Settings {
  float lat, lon;
  bool locSet;            // false until a location is chosen
  char locName[33];
  bool tempF;
  uint8_t windUnit;
  bool h24, seconds;      // seconds: next to the big clock
  bool timeAll;           // the time takes the place of the Home icon on the other screens
  Alarm alarms[MAX_ALARMS];
  uint8_t snoozeMin, ringMin, volume;  // volume 0..100
  uint8_t hourBeep;
  uint16_t presets[4];    // timer presets, minutes
  Ticker tickers[MAX_TICKERS];
  uint8_t homeTickers;    // bit per ticker: takes its turn on Home
  bool onHome(int i) const { return tickers[i].symbol[0] && (homeTickers >> i & 1); }
  uint8_t quoteMin;       // minutes between price updates while a market is open
  uint8_t theme, brightness, colorStrength, warmth;
  bool nightDim, nightClock;
  uint8_t nightFrom, nightTo, nightBrightness;
  uint8_t idleMode;
  uint16_t idleSec;
  uint8_t rotateMask;     // bit per ScreenId
  uint8_t modules;        // bit per ScreenId and MOD_CALENDAR
  bool has(uint8_t m) const { return m == SC_HOME || (modules >> m & 1); }
  uint8_t screens() const { return (modules | 1 << SC_HOME) & ((1 << SC_COUNT) - 1); }
  uint8_t cardOrder[HOME_CARDS];    // ScreenIds, from left to right
  uint8_t iconOrder[SC_COUNT - 1];  // the same for the bar, after Home
  uint8_t icon(int i) const { return i ? iconOrder[i - 1] : (uint8_t)SC_HOME; }
  bool flip, invert, led;
  int16_t calX0, calX1, calY0, calY1;  // raw touch values at the screen edges
  char hostname[33];
  char tz[64], tzName[48];  // POSIX rule used by the device, IANA name it came from
  char webPass[33];
};

// ---- weather ----
enum Cond : uint8_t { CD_CLEAR = 0, CD_PARTLY, CD_CLOUDY, CD_FOG, CD_DRIZZLE, CD_RAIN, CD_SNOW, CD_STORM, CD_COUNT };
Cond condFromWmo(int code);
const char* condName(uint8_t c);

#define WX_HOURS 24
#define WX_DAYS  5
struct Weather {
  uint32_t ts;            // millis() of the last good update, 0 = none
  bool day;
  uint8_t cond, humidity;
  float temp, feels;      // Celsius
  float wind, gust, dir;  // km/h, degrees
  uint8_t nHours, nDays;
  time_t hour0;
  float hTemp[WX_HOURS];
  uint8_t hRain[WX_HOURS];  // % chance
  struct Day { time_t t; uint8_t cond, rain; float hi, lo; } days[WX_DAYS];
};
#define WX_MAX_AGE_MS 10800000UL  // older than this is marked as old

// ---- markets ----
struct Quote {
  uint32_t ts;            // millis() of the last good update, 0 = none
  float price, prev, hi, lo, hi52, lo52;
  char currency[5];
  time_t start, end;      // today's regular session
  uint8_t n;
  float close[SPARK_MAX];
  float span;             // how much of the session the points cover, 0..1
};
inline float quoteChange(const Quote& q) { return q.price - q.prev; }
inline float quotePct(const Quote& q) { return q.prev > 0 ? (q.price - q.prev) / q.prev * 100 : 0; }
inline bool quoteOpen(const Quote& q, time_t now) { return q.ts && now >= q.start && now < q.end; }
void fmtPrice(char* b, int n, float v);  // 87.65, 5,012.40, 47,067

// ---- calendar ----
struct Month { int year, month, days, first; };  // month 0..11, first = weekday of the 1st, 0 = Sunday
Month monthAt(int year, int month);              // month may be outside 0..11

// ---- alarms ----
time_t alarmNext(const Alarm& a, time_t after);  // next time it rings after that moment, 0 = never
time_t alarmNextAny(const Alarm* a, time_t after, int* which);
void alarmDaysText(uint8_t days, char* b, int n);  // "Once", "Weekdays", "Mon, Wed"

// Decides when an alarm rings. Call often; changes to alarms, time zone or clock are noticed.
struct AlarmWatch {
  time_t next[MAX_ALARMS];
  time_t last;
  uint32_t hash;
  void reset() { last = 0; }
  int poll(const Alarm* a, time_t now, uint32_t tzHash);  // alarm that rings now, or -1
};
#define ALARM_LATE_S 300  // an alarm this late still rings (e.g. after a restart), later ones are skipped

// ---- timer ----
enum TimerState : uint8_t { TM_IDLE = 0, TM_RUN, TM_PAUSE };
struct Timer {
  uint8_t state;
  uint32_t setS;    // chosen length
  uint32_t totalS;  // length of this run, with added minutes
  uint32_t endMs, leftMs;
  void start(uint32_t ms);
  void pause(uint32_t ms);
  void add(uint32_t ms, int32_t s);  // changes the length, or the time left while running
  void step(uint32_t ms, int h, int m, int s);  // one arrow press; not started: each part turns over by itself
  void cancel() { state = TM_IDLE; }
  uint32_t left(uint32_t ms) const;  // milliseconds
  bool done(uint32_t ms);            // true once, when the time is up
};

bool hourIn(int hour, int from, int to);  // [from, to), past midnight too
