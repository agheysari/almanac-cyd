// Settings, data and small rules shared by the whole firmware. No hardware in here.
#pragma once
#include <stdint.h>
#include <time.h>

#define FW_NAME    "Almanac"
#define FW_VERSION "1.9.0"

#define MAX_ALARMS  5
#define MAX_TICKERS 8
#define MAX_DATES   16
#define MAX_CLOCKS  6    // cities of the world clock
#define MAX_LAPS    99
#define SPARK_MAX   48   // points kept per price chart
#define CLOCK_VALID 1700000000  // the clock has been set if time() is past this

// These numbers are in the saved settings: new ones go at the end. Each is a
// bit of a module that can be switched off, except Home. The calendar has no
// icon in the bar: it opens from Home.
enum ScreenId : uint8_t { SC_HOME = 0, SC_WEATHER, SC_SKY, SC_TIMER, SC_ALARMS, SC_MARKETS, MOD_CALENDAR, SC_STOPWATCH, SC_WORLD, SC_COUNT };
#define HOME_CARDS   3    // tiles on Home
#define CARD_KINDS   (1 << SC_WEATHER | 1 << SC_SKY | 1 << SC_MARKETS | 1 << SC_WORLD)  // what a tile can show
#define BAR_ICONS    (SC_COUNT - 1)
#define MOD_ALL      (((1 << SC_COUNT) - 1) & ~(1 << SC_HOME))
#define MOD_OLD      126  // the ones up to version 1.8, whose settings don't say which they know
#define SCREENS_ALL  (((1 << SC_COUNT) - 1) & ~(1 << MOD_CALENDAR))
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

// Reasons to be told about a price; 0 = off
struct PriceAlert { float above, below, move; };  // move: % since yesterday's close, up or down

enum Repeat : uint8_t { DR_ONCE = 0, DR_YEAR, DR_WEEK, DR_2WEEKS, DR_MONTH, DR_COUNT };
struct DateNote {
  uint16_t year;
  uint8_t month, day;     // 1..12, 1..31
  uint8_t repeat;
  char name[21];          // empty = unused
};

struct WorldClock {
  char name[17];          // empty = unused
  char tz[64], zone[34];  // POSIX rule used by the device, IANA name it came from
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
  PriceAlert alerts[MAX_TICKERS];  // one per ticker
  DateNote dates[MAX_DATES];
  int8_t dateDays;        // how many days before a date Home shows it, 0 = on the day, -1 = never
  WorldClock clocks[MAX_CLOCKS];
  uint8_t rainPct;        // chance from which Home warns of rain, 0 = never
  uint8_t quoteMin;       // minutes between price updates while a market is open
  uint8_t theme, brightness, colorStrength, warmth;
  bool autoBright;        // follow the light in the room: brightness in a lit one,
  uint8_t darkBrightness; // and this in a dark one
  bool nightDim, nightClock;
  uint8_t nightFrom, nightTo, nightBrightness;
  uint8_t idleMode;
  uint16_t idleSec;
  uint16_t rotateMask;    // bit per ScreenId
  uint16_t modules;       // the same
  bool has(uint8_t m) const { return m == SC_HOME || (modules >> m & 1); }
  uint16_t screens() const { return (modules | 1 << SC_HOME) & SCREENS_ALL; }
  uint8_t cardOrder[HOME_CARDS];    // from left to right: a ScreenId out of CARD_KINDS, each once at most, or 0 for nothing
  uint8_t iconOrder[BAR_ICONS - 1];  // the same for the bar, after Home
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
  uint8_t hRain[WX_HOURS];  // % chance during the hour before
  uint8_t hCond[WX_HOURS];  // CD_COUNT = not known
  struct Day { time_t t; uint8_t cond, rain; float hi, lo; } days[WX_DAYS];
};
#define WX_MAX_AGE_MS 10800000UL  // older than this is marked as old
#define RAIN_AHEAD_S  43200       // how far a warning looks ahead: no hour comes twice
// The next hour with at least that chance of rain or snow, -1 = none, or it is wet already. at: when it begins.
int rainAhead(const Weather& w, time_t now, int pct, time_t* at);

// ---- markets ----
struct Quote {
  uint32_t ts;            // millis() of the last good update, 0 = none
  float price, prev, hi, lo, hi52, lo52;
  char currency[5];
  time_t start, end;      // today's regular session
  uint8_t n;
  float close[SPARK_MAX];
  bool today;             // the points are from the current session
  float span;             // how much of the session the points cover, 0..1
};
inline float quoteChange(const Quote& q) { return q.price - q.prev; }
inline float quotePct(const Quote& q) { return q.prev > 0 ? (q.price - q.prev) / q.prev * 100 : 0; }
inline bool quoteOpen(const Quote& q, time_t now) { return q.ts && now >= q.start && now < q.end; }
void fmtPrice(char* b, int n, float v);  // 87.65, 5,012.40, 47,067

enum HitKind : uint8_t { PH_NONE = 0, PH_ABOVE, PH_BELOW, PH_MOVE };
struct PriceHit {
  uint8_t kind;           // what to tell, until somebody has seen it
  float value;            // the price that was set, or the % move
  time_t day;             // session of the last alert for a move, and its size:
  float move;             // once a day is enough, unless a larger one is set
};
// True if there is something new to tell. A price goes off once and is then taken out of a.
bool priceCheck(PriceAlert& a, PriceHit& h, const Quote& q, time_t now);

// ---- calendar ----
struct Month { int year, month, days, first; };  // month 0..11, first = weekday of the 1st, 0 = Sunday
Month monthAt(int year, int month);              // month may be outside 0..11
bool dateOn(const DateNote& d, int year, int month, int day);  // is it that day? month 0..11
int dateIn(const DateNote& d, const struct tm& today, int max);  // days until it comes, -1 = more than max

// ---- world clock ----
// Seconds east of UTC at that moment, by a POSIX rule like "CET-1CEST,M3.5.0,M10.5.0/3".
// False if the rule isn't understood. The C library can only do one zone at a time.
bool tzOffset(const char* rule, time_t t, int32_t* off);
int32_t localOffset(const struct tm& local, time_t t);  // the same for the clock's own zone
long dayNumber(int year, int month, int day);           // to count days; month 0..11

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

// ---- stopwatch ----
#define SW_MAX_MS 359999900UL  // 99:59:59.9
struct Stopwatch {
  bool run;
  uint8_t laps;
  uint32_t startMs, keptMs;
  uint32_t lap[MAX_LAPS];             // time on the watch at the end of each, in whole tenths
  uint32_t time(uint32_t ms) const;   // milliseconds
  void toggle(uint32_t ms);
  void addLap(uint32_t ms);
  void reset() { run = false; laps = 0; keptMs = 0; }
};

// ---- light ----
// From the sensor's millivolts and the screen's own light (0..255), which falls
// on it too: 0 = dark room, 1 = lit. See ADR-0010.
float roomLight(float mv, float backlight);

bool hourIn(int hour, int from, int to);  // [from, to), past midnight too
