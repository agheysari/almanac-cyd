#include "model.h"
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

bool hourIn(int h, int from, int to) {
  if (from == to) return false;
  return from < to ? h >= from && h < to : h >= from || h < to;
}
