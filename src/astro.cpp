// Low-precision formulas from Jean Meeus, "Astronomical Algorithms" (2nd ed.):
// chapter 25 for the sun, the largest terms of chapter 47 for the moon.
#include "astro.h"

static const double RAD = M_PI / 180;
static double wrap(double d) { d = fmod(d, 360); return d < 0 ? d + 360 : d; }
static double centuries(time_t t) { return ((double)t / 86400 + 2440587.5 - 2451545.0 + 70.0 / 86400) / 36525; }  // 70 s: UTC to TT

static double sunLongitude(double T) {
  double M = (357.52911 + 35999.05029 * T) * RAD;
  double C = (1.914602 - 0.004817 * T) * sin(M) + 0.019993 * sin(2 * M) + 0.000289 * sin(3 * M);
  return wrap(280.46646 + 36000.76983 * T + C - 0.00569);
}

// declination (radians) and equation of time (degrees)
static void sunPosition(time_t t, double& dec, double& eqt) {
  double T = centuries(t), l = sunLongitude(T) * RAD, e = (23.439291 - 0.0130042 * T) * RAD;
  dec = asin(sin(e) * sin(l));
  double ra = atan2(cos(e) * sin(l), cos(l)) / RAD;
  eqt = wrap(280.46646 + 36000.76983 * T - 0.0057183 - ra + 180) - 180;
}

static double hourAngle(double lon, time_t t, double eqt) {
  double day = (double)(t % 86400) / 240;  // degrees since 0:00 UTC
  return wrap(day + lon + eqt) - 180;
}

float sunAltitude(double lat, double lon, time_t t) {
  double dec, eqt;
  sunPosition(t, dec, eqt);
  double h = hourAngle(lon, t, eqt) * RAD;
  return asin(sin(lat * RAD) * sin(dec) + cos(lat * RAD) * cos(dec) * cos(h)) / RAD;
}

// When the sun passes altitude alt before (side -1) or after (side 1) noon; 0 = it doesn't.
static time_t crossing(double lat, double lon, time_t noon, double alt, int side, double* cosH) {
  time_t t = noon;
  for (int i = 0; i < 4; i++) {
    double dec, eqt;
    sunPosition(t, dec, eqt);
    double c = (sin(alt * RAD) - sin(lat * RAD) * sin(dec)) / (cos(lat * RAD) * cos(dec));
    if (cosH) *cosH = c;
    if (c < -1 || c > 1) return 0;
    double want = side * acos(c) / RAD, have = hourAngle(lon, t, eqt);
    double diff = wrap(want - have + 180) - 180;
    if (i == 0) diff = want - have;  // the first step may be up to half a day
    t += (time_t)lround(diff * 240);
  }
  return t;
}

SunTimes sunTimes(double lat, double lon, time_t day) {
  SunTimes s = {};
  time_t t = day;
  for (int i = 0; i < 3; i++) {
    double dec, eqt;
    sunPosition(t, dec, eqt);
    t -= (time_t)lround(hourAngle(lon, t, eqt) * 240);
  }
  s.noon = t;
  double c = 0;
  s.rise = crossing(lat, lon, t, -0.833, -1, &c);  // refraction and the sun's radius
  if (s.rise) s.set = crossing(lat, lon, t, -0.833, 1, nullptr);
  if (!s.rise || !s.set) {
    s.kind = c < 0 ? SUN_ALWAYS_UP : SUN_ALWAYS_DOWN;
    s.rise = s.set = 0;
  }
  s.dawn = crossing(lat, lon, t, -6, -1, nullptr);
  s.dusk = crossing(lat, lon, t, -6, 1, nullptr);
  return s;
}

static double elongation(time_t t) {
  double T = centuries(t);
  double Lp = 218.3164477 + 481267.88123421 * T, D = wrap(297.8501921 + 445267.1114034 * T) * RAD;
  double M = wrap(357.5291092 + 35999.0502909 * T) * RAD, Mp = wrap(134.9633964 + 477198.8675055 * T) * RAD;
  double F = wrap(93.2720950 + 483202.0175233 * T) * RAD;
  static const struct { int8_t d, m, mp, f; float a; } K[] = {
    {0, 0, 1, 0, 6.288774}, {2, 0, -1, 0, 1.274027}, {2, 0, 0, 0, 0.658314}, {0, 0, 2, 0, 0.213618},
    {0, 1, 0, 0, -0.185116}, {0, 0, 0, 2, -0.114332}, {2, 0, -2, 0, 0.058793}, {2, -1, -1, 0, 0.057066},
    {2, 0, 1, 0, 0.053322}, {2, -1, 0, 0, 0.045758}, {0, 1, -1, 0, -0.040923}, {1, 0, 0, 0, -0.034720},
    {0, 1, 1, 0, -0.030383}, {2, 0, 0, -2, 0.015327}, {0, 0, 1, 2, -0.012528}, {0, 0, 1, -2, 0.010980},
    {4, 0, -1, 0, 0.010675}, {0, 0, 3, 0, 0.010034}, {4, 0, -2, 0, 0.008548}, {2, 1, -1, 0, -0.007888},
    {2, 1, 0, 0, -0.006766}, {1, 0, -1, 0, -0.005163}, {1, 1, 0, 0, 0.004987}, {2, -1, 1, 0, 0.004036},
  };
  double l = Lp;
  for (auto& k : K) l += k.a * sin(k.d * D + k.m * M + k.mp * Mp + k.f * F);
  return wrap(l - sunLongitude(T));
}

float moonAge(time_t t) { return (float)elongation(t); }

time_t moonNext(time_t after, float age) {
  const double RATE = 360 / 29.530589;  // degrees a day, on average
  time_t t = after + (time_t)(wrap(age - elongation(after)) / RATE * 86400);
  for (int i = 0; i < 5; i++) t += (time_t)((wrap(age - elongation(t) + 180) - 180) / RATE * 86400);
  // the average speed can land just before the start
  if (t <= after) return moonNext(after + 5 * 86400, age);
  return t;
}

const char* moonName(float a) {
  // the four named moments get about a day, centred on them
  if (a < 6.1f || a > 353.9f) return "New moon";
  if (a < 83.9f) return "Waxing crescent";
  if (a < 96.1f) return "First quarter";
  if (a < 173.9f) return "Waxing gibbous";
  if (a < 186.1f) return "Full moon";
  if (a < 263.9f) return "Waning gibbous";
  if (a < 276.1f) return "Last quarter";
  return "Waning crescent";
}
