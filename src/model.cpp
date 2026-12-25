#include "model.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Cond condFromWmo(int c) {
  if (c <= 1) return CD_CLEAR;
  if (c == 2) return CD_PARTLY;
  if (c == 3) return CD_CLOUDY;
  if (c <= 48) return CD_FOG;
  if (c <= 57) return CD_DRIZZLE;
  if (c <= 67) return CD_RAIN;
  if (c <= 77) return CD_SNOW;
  if (c <= 82) return CD_RAIN;
  if (c <= 86) return CD_SNOW;
  return CD_STORM;
}

const char* condName(uint8_t c) {
  static const char* const N[] = {"Clear", "Partly cloudy", "Cloudy", "Fog", "Drizzle", "Rain", "Snow", "Thunderstorm"};
  return c < CD_COUNT ? N[c] : "?";
}

int rainAhead(const Weather& w, time_t now, int pct, time_t* at) {
  if (!w.ts || !pct || (w.cond >= CD_DRIZZLE && w.cond < CD_COUNT)) return -1;
  for (int i = 0; i < w.nHours; i++) {
    time_t end = w.hour0 + i * 3600, start = end - 3600;
    if (end <= now) continue;
    if (start - now > RAIN_AHEAD_S) break;
    if (w.hRain[i] < pct) continue;
    if (at) *at = start;
    return i;
  }
  return -1;
}

void fmtPrice(char* b, int n, float v) {
  float a = fabsf(v);
  if (a >= 9999.5f) {
    long l = lroundf(v);
    if (labs(l) >= 1000000) snprintf(b, n, "%ld,%03ld,%03ld", l / 1000000, labs(l) / 1000 % 1000, labs(l) % 1000);
    else snprintf(b, n, "%ld,%03ld", l / 1000, labs(l) % 1000);
  } else if (a >= 999.995f) {
    long c = lroundf(a * 100);
    snprintf(b, n, "%s%ld,%03ld.%02ld", v < 0 ? "-" : "", c / 100000, c / 100 % 1000, c % 100);
  } else snprintf(b, n, a < 1 && a > 0 ? "%.4f" : "%.2f", v);
}

bool priceCheck(PriceAlert& a, PriceHit& h, const Quote& q, time_t now) {
  if (!q.ts || q.price <= 0) return false;
  if (h.kind == PH_MOVE && q.today && q.start > h.day) h.kind = PH_NONE;  // yesterday's news
  if (a.above > 0 && q.price >= a.above) {
    h.kind = PH_ABOVE;
    h.value = a.above;
    a.above = 0;
    return true;
  }
  if (a.below > 0 && q.price <= a.below) {
    h.kind = PH_BELOW;
    h.value = a.below;
    a.below = 0;
    return true;
  }
  float p = quotePct(q);
  // only a move of today: before the first trade it is still yesterday's, at the weekend Friday's
  if (a.move <= 0 || fabsf(p) < a.move || !q.today || now < q.start || now > q.end + 1800) return false;
  if (h.day == q.start && a.move <= h.move) return false;
  h.day = q.start;
  h.move = a.move;
  if (h.kind == PH_ABOVE || h.kind == PH_BELOW) return false;  // nobody has seen that yet, and it says more
  h.kind = PH_MOVE;
  h.value = p;
  return true;
}

// ---- calendar ----

Month monthAt(int y, int m) {
  y += m / 12;
  m %= 12;
  if (m < 0) { m += 12; y--; }
  static const uint8_t DAYS[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}, SHIFT[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
  int v = m < 2 ? y - 1 : y;  // Sakamoto's weekday rule
  return {y, m, DAYS[m] + (m == 1 && leap), (v + v / 4 - v / 100 + v / 400 + SHIFT[m] + 1) % 7};
}

long dayNumber(int y, int m, int d) {  // days since 1 March of year 0
  if (m < 2) y--;
  return 365L * y + y / 4 - y / 100 + y / 400 + (153 * ((m + 10) % 12) + 2) / 5 + d - 1;
}

bool dateOn(const DateNote& n, int y, int m, int d) {
  if (!n.name[0]) return false;
  // the 31st in a short month, or 29 February: on the last day
  int len = monthAt(y, m).days, day = n.day < len ? n.day : len;
  if (n.repeat == DR_YEAR) return m == n.month - 1 && d == day;
  long k = dayNumber(y, m, d) - dayNumber(n.year, n.month - 1, n.day);
  switch (n.repeat) {
    case DR_WEEK: return k >= 0 && k % 7 == 0;
    case DR_2WEEKS: return k >= 0 && k % 14 == 0;
    case DR_MONTH: return k >= 0 && d == day;
    default: return k == 0;
  }
}

int dateIn(const DateNote& n, const struct tm& t, int max) {
  Month m = monthAt(t.tm_year + 1900, t.tm_mon);
  for (int i = 0, d = t.tm_mday; i <= max; i++, d++) {
    if (d > m.days) {
      m = monthAt(m.year, m.month + 1);
      d = 1;
    }
    if (dateOn(n, m.year, m.month, d)) return i;
  }
  return -1;
}

// ---- alarms ----

time_t alarmNext(const Alarm& a, time_t after) {
  if (!a.used || !a.on) return 0;
  struct tm t0;
  localtime_r(&after, &t0);
  for (int d = 0; d <= 8; d++) {
    struct tm t = t0;
    t.tm_mday += d;
    t.tm_hour = a.hour;
    t.tm_min = a.minute;
    t.tm_sec = 0;
    t.tm_isdst = -1;  // mktime works out whether summer time applies on that day
    time_t at = mktime(&t);
    if (at <= after) continue;
    // the date's own weekday: a skipped hour can't move the alarm to another day
    if (a.days && !(a.days & (1 << ((t0.tm_wday + d) % 7)))) continue;
    return at;
  }
  return 0;
}

time_t alarmNextAny(const Alarm* a, time_t after, int* which) {
  time_t best = 0;
  for (int i = 0; i < MAX_ALARMS; i++) {
    time_t t = alarmNext(a[i], after);
    if (t && (!best || t < best)) {
      best = t;
      if (which) *which = i;
    }
  }
  return best;
}

void alarmDaysText(uint8_t days, char* b, int n) {
  static const char* const D[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  days &= 127;
  if (days == 0) snprintf(b, n, "Once");
  else if (days == 127) snprintf(b, n, "Every day");
  else if (days == 0x3E) snprintf(b, n, "Weekdays");
  else if (days == 0x41) snprintf(b, n, "Weekends");
  else {
    int o = 0;
    b[0] = 0;
    for (int i = 0; i < 7 && o < n; i++)
      if (days & (1 << i)) o += snprintf(b + o, n - o, "%s%s", o ? ", " : "", D[i]);
  }
}

int AlarmWatch::poll(const Alarm* a, time_t now, uint32_t tzHash) {
  if (now < CLOCK_VALID) return -1;
  uint32_t h = tzHash;
  for (int i = 0; i < MAX_ALARMS; i++)
    h = h * 1000003u + (a[i].hour | a[i].minute << 8 | a[i].days << 16 | (uint32_t)a[i].on << 24 | (uint32_t)a[i].used << 25);
  // start-up, an edited alarm, another time zone, or the clock was put back
  if (!last || h != hash || now < last - 1) {
    for (int i = 0; i < MAX_ALARMS; i++) next[i] = alarmNext(a[i], now - 1);
    hash = h;
  }
  last = now;
  int ring = -1;
  for (int i = 0; i < MAX_ALARMS; i++) {
    if (!next[i] || now < next[i]) continue;
    if (now - next[i] <= ALARM_LATE_S) ring = i;
    next[i] = alarmNext(a[i], now);
  }
  return ring;
}

// ---- world clock ----

static bool tzWord(const char*& p) {  // "CET" or "<+0530>"
  const char* a = p;
  if (*p == '<') {
    while (*p && *p != '>') p++;
    return *p && ++p - a >= 5;
  }
  while (isalpha((unsigned char)*p)) p++;
  return p - a >= 3;
}

static bool tzNumber(const char*& p, int& v, int lo, int hi) {
  if (!isdigit((unsigned char)*p)) return false;
  for (v = 0; isdigit((unsigned char)*p) && v < 1000; p++) v = v * 10 + *p - '0';
  return v >= lo && v <= hi;
}

static bool tzTime(const char*& p, int32_t& s, int maxHours) {  // "-5", "+5:30"
  const bool neg = *p == '-';
  if (*p == '-' || *p == '+') p++;
  int h, m = 0, x = 0;
  if (!tzNumber(p, h, 0, maxHours)) return false;
  if (*p == ':' && !tzNumber(++p, m, 0, 59)) return false;
  if (*p == ':' && !tzNumber(++p, x, 0, 59)) return false;
  s = h * 3600 + m * 60 + x;
  if (neg) s = -s;
  return true;
}

struct TzDay { int month, week, wday; int32_t at; };  // week 5 = the last one
static bool tzDay(const char*& p, TzDay& r) {  // ",M3.5.0/2"
  if (*p != ',' || p[1] != 'M') return false;
  p += 2;
  if (!tzNumber(p, r.month, 1, 12) || *p != '.' || !tzNumber(++p, r.week, 1, 5) || *p != '.' || !tzNumber(++p, r.wday, 0, 6)) return false;
  r.at = 7200;
  return *p != '/' || tzTime(++p, r.at, 167);
}
static int64_t tzMoment(const TzDay& r, int year) {  // seconds since 1970, by the clock on the wall
  const Month m = monthAt(year, r.month - 1);
  int d = 1 + (r.wday - m.first + 7) % 7 + (r.week - 1) * 7;
  while (d > m.days) d -= 7;
  return (int64_t)(dayNumber(year, r.month - 1, d) - dayNumber(1970, 0, 1)) * 86400 + r.at;
}

bool tzOffset(const char* p, time_t t, int32_t* off) {
  int32_t west, summer;
  if (!tzWord(p) || !tzTime(p, west, 24)) return false;
  *off = -west;
  if (!*p) return true;
  if (!tzWord(p)) return false;
  summer = *off + 3600;
  if (*p && *p != ',') {
    if (!tzTime(p, west, 24)) return false;
    summer = -west;
  }
  TzDay a = {3, 2, 0, 7200}, b = {11, 1, 0, 7200};
  if (*p && (!tzDay(p, a) || !tzDay(p, b) || *p)) return false;
  struct tm x;
  time_t local = t + *off;
  gmtime_r(&local, &x);
  const int64_t from = tzMoment(a, x.tm_year + 1900) - *off, to = tzMoment(b, x.tm_year + 1900) - summer;
  if (from < to ? t >= from && t < to : t >= from || t < to) *off = summer;  // over New Year in the south
  return true;
}

int32_t localOffset(const struct tm& l, time_t t) {
  return (int64_t)(dayNumber(l.tm_year + 1900, l.tm_mon, l.tm_mday) - dayNumber(1970, 0, 1)) * 86400 + l.tm_hour * 3600 + l.tm_min * 60 + l.tm_sec - t;
}

// ---- stopwatch ----

uint32_t Stopwatch::time(uint32_t ms) const {
  uint32_t v = keptMs + (run ? ms - startMs : 0);
  return v > SW_MAX_MS ? SW_MAX_MS : v;
}

void Stopwatch::toggle(uint32_t ms) {
  keptMs = time(ms);
  startMs = ms;
  run = !run && keptMs < SW_MAX_MS;
}

void Stopwatch::addLap(uint32_t ms) {
  uint32_t v = time(ms) / 100 * 100;
  if (run && laps < MAX_LAPS && v > (laps ? lap[laps - 1] : 0)) lap[laps++] = v;
}

// ---- timer ----

void Timer::start(uint32_t ms) {
  if (state == TM_RUN) return;
  if (state == TM_IDLE) {
    if (!setS) return;
    totalS = setS;
    leftMs = setS * 1000;
  }
  endMs = ms + leftMs;
  state = TM_RUN;
}

void Timer::pause(uint32_t ms) {
  if (state != TM_RUN) return;
  leftMs = left(ms);
  state = TM_PAUSE;
}

void Timer::add(uint32_t ms, int32_t s) {
  const int32_t MAX_S = 24 * 3600 - 1;
  if (state == TM_IDLE) {
    int32_t v = (int32_t)setS + s;
    setS = v < 60 ? 60 : v > MAX_S ? MAX_S : v;
    return;
  }
  int32_t l = (int32_t)(left(ms) / 1000);
  if (l + s < 1 || l + s > MAX_S) return;
  totalS = (int32_t)totalS + s < l + s ? l + s : totalS + s;
  leftMs = left(ms) + s * 1000;
  endMs = ms + leftMs;
}

uint32_t Timer::left(uint32_t ms) const {
  if (state == TM_IDLE) return setS * 1000;
  if (state == TM_PAUSE) return leftMs;
  int32_t l = (int32_t)(endMs - ms);
  return l > 0 ? l : 0;
}

void Timer::step(uint32_t ms, int h, int m, int s) {
  if (state != TM_IDLE) return add(ms, h * 3600 + m * 60 + s);
  h = (setS / 3600 + h + 24) % 24;
  m = (setS / 60 % 60 + m + 60) % 60;
  s = (setS % 60 + s + 60) % 60;
  setS = h * 3600 + m * 60 + s;
}

bool Timer::done(uint32_t ms) {
  if (state != TM_RUN || left(ms)) return false;
  state = TM_IDLE;
  return true;
}

float roomLight(float mv, float backlight) {
  // The sensor and a 1 M resistor side by side, below another 1 M at 3.3 V. In
  // microsiemens it goes up evenly with the light: 0.6 in a very dim room, and
  // the screen at full brightness adds 1.2.
  if (mv < 1) mv = 1;
  float g = (3300 - mv) / mv - 1 - 0.005f * backlight;
  const float DARK = 0.3f, LIT = 10;
  if (g <= DARK) return 0;
  return g >= LIT ? 1 : logf(g / DARK) / logf(LIT / DARK);
}

bool hourIn(int h, int from, int to) {
  if (from == to) return false;
  return from < to ? h >= from && h < to : h >= from || h < to;
}
