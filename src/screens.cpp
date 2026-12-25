// Layout, in screen coordinates (320x240):
//   0..203   the current screen
//   206..239 the icon bar
// Buttons register their touch zone while they are drawn (zone()), so what you
// see is what you can tap.
#include "screens.h"
#include <stdio.h>
#include <string.h>

const char* const SCREEN_NAMES[SC_COUNT] = {"Home", "Weather", "Sky", "Timer", "Alarms", "Markets", "Calendar", "Stopwatch", "World clock"};

// Keep in step with THEMES in web/index.html
const Palette THEMES[THEME_COUNT] = {
  // Dusk: deep blue with a warm lamp
  {0x0A0F1E, 0x161E36, 0x2C3860, 0xF6F2E8, 0x97A2C4, 0xFFB454, 0x6FB7FF, 0x5BD69A, 0xFF7070, 0xFFC94D, 0xC9D3E8},
  // Graphite: neutral greys on black
  {0x000000, 0x181818, 0x363636, 0xFFFFFF, 0xA0A0A0, 0xFF9F1C, 0x7CC4FF, 0x5BD69A, 0xFF6464, 0xFFC94D, 0xD0D0D0},
  // Tide: green-blue water
  {0x03161A, 0x0B2A31, 0x1D4C56, 0xEAFBF8, 0x86B0B4, 0x3FE0C5, 0x82BCFF, 0x8CE88C, 0xFF8468, 0xFFD166, 0xC4DEE0},
  // Plum
  {0x160A1C, 0x2A1534, 0x4B2B59, 0xFCF0F9, 0xB896BC, 0xFF85BB, 0x93B9FF, 0x70DDA8, 0xFF7562, 0xFFCF6B, 0xDCCBE2},
  // Forest
  {0x07120A, 0x142519, 0x2B4632, 0xF1F7EA, 0x93AE96, 0xD9C35A, 0x7FC6E8, 0x7BE08B, 0xFF7B5E, 0xFFD25E, 0xCAD8C8},
  // Paper: for bright rooms
  {0xEFEADD, 0xFFFDF6, 0xCFC7B4, 0x22252D, 0x676B78, 0xB84A08, 0x1F6FB2, 0x17783F, 0xBE2A24, 0xE59A0C, 0x8F99AB},
};

Ui gUi = {};
Zone gZones[40];
int gZoneCount = 0;

enum Act : uint8_t {
  A_NONE = 0, A_NAV, A_INFO, A_BACK, A_QUOTE, A_MPAGE,
  A_T_PRESET, A_T_ADD, A_T_MANUAL, A_T_HOUR, A_T_MIN, A_T_SEC, A_T_GO, A_T_CANCEL,
  A_AL_NEW, A_AL_EDIT, A_AL_TOGGLE, A_E_HOUR, A_E_MIN, A_E_DAY, A_E_SAVE, A_E_DELETE,
  A_STOP, A_SNOOZE, A_AGAIN, A_BRIGHT, A_WIFI, A_CALIB, A_MISSED, A_CAL, A_CAL_STEP, A_CAL_NOW, A_CAL_DAY, A_NOTE,
  A_SW_GO, A_SW_LAP, A_SW_RESET, A_SW_PAGE,
};

static Col BG, CARD, LINE, TEXT, DIM, ACC, COOL, UP, DOWN, SUN, CLOUD;

static void usePalette(const Palette& p) {
  BG = rgb(p.bg); CARD = rgb(p.card); LINE = rgb(p.line); TEXT = rgb(p.text); DIM = rgb(p.dim); ACC = rgb(p.acc);
  COOL = rgb(p.cool); UP = rgb(p.up); DOWN = rgb(p.down); SUN = rgb(p.sun); CLOUD = rgb(p.cloud);
}

static void zone(Canvas& c, int x, int y, int w, int h, uint8_t act, int arg = 0, bool rep = false) {
  if (c.y0 != 0 || gZoneCount >= (int)(sizeof(gZones) / sizeof(gZones[0]))) return;  // once per frame is enough
  gZones[gZoneCount++] = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, act, (int8_t)arg, rep};
}

static void button(Canvas& c, int x, int y, int w, int h, const char* label, uint8_t act, int arg = 0, bool strong = false,
                   bool rep = false, const Font& f = F16) {
  c.roundRect(x, y, w, h, 8, strong ? ACC : LINE);
  c.text(f, label, x + w / 2, y + (h - f.cap) / 2, strong ? BG : TEXT, CENTER);
  zone(c, x, y, w, h, act, arg, rep);
}

static void backArrow(Canvas& c, int cx, int cy) {
  c.line(cx + 4, cy - 7, cx - 4, cy, 2.6f, ACC);
  c.line(cx - 4, cy, cx + 4, cy + 7, 2.6f, ACC);
}

// ---- number and time formats ----

static void fmtClock(char* b, int n, const Settings& s, int h, int m, bool ampm) {
  if (s.h24) snprintf(b, n, "%02d:%02d", h, m);
  else snprintf(b, n, "%d:%02d%s", h % 12 ? h % 12 : 12, m, !ampm ? "" : h < 12 ? " am" : " pm");
}
static void fmtTime(char* b, int n, const Settings& s, time_t t, bool ampm = true) {
  if (!t) { snprintf(b, n, "\xE2\x80\x93"); return; }
  struct tm x;
  localtime_r(&t, &x);
  fmtClock(b, n, s, x.tm_hour, x.tm_min, ampm);
}
static void fmtDay(char* b, int n, time_t t) {
  struct tm x;
  localtime_r(&t, &x);
  char d[12];
  strftime(d, sizeof(d), "%b", &x);
  snprintf(b, n, "%d %s", x.tm_mday, d);
}
static int temp(const Settings& s, float c) { return (int)lroundf(s.tempF ? c * 1.8f + 32 : c); }
static void fmtTemp(char* b, int n, const Settings& s, float c) { snprintf(b, n, "%d\xC2\xB0", temp(s, c)); }
static void fmtIn(char* b, int n, int32_t sec) {  // "9h 46m"
  int m = (sec + 59) / 60;
  if (m >= 1440) snprintf(b, n, "%dd %dh", m / 1440, m / 60 % 24);
  else if (m >= 60) snprintf(b, n, "%dh %02dm", m / 60, m % 60);
  else snprintf(b, n, "%d min", m);
}
static void fmtLeft(char* b, int n, uint32_t ms) {
  uint32_t s = (ms + 999) / 1000;
  if (s >= 3600) snprintf(b, n, "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
  else snprintf(b, n, "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}
// Rounded down to tenths: a stopwatch shows what has passed
static void fmtWatch(char* b, int n, uint32_t ms) {
  const unsigned t = ms / 100, s = t / 10;
  if (s >= 3600) snprintf(b, n, "%u:%02u:%02u.%u", s / 3600, s / 60 % 60, s % 60, t % 10);
  else snprintf(b, n, "%02u:%02u.%u", s / 60, s % 60, t % 10);
}
static const char* tickerName(const Ticker& t) { return t.name[0] ? t.name : t.symbol; }

// ---- pictures ----

static void cloud(Canvas& c, float x, float y, float s, Col col) {
  c.disc(x - 0.20f * s, y + 0.04f * s, 0.17f * s, col);
  c.disc(x + 0.04f * s, y - 0.08f * s, 0.24f * s, col);
  c.disc(x + 0.27f * s, y + 0.06f * s, 0.15f * s, col);
  int l = (int)lroundf(x - 0.20f * s), r = (int)lroundf(x + 0.27f * s), t = (int)lroundf(y), b = (int)lroundf(y + 0.21f * s);
  c.rect(l, t, r - l + 1, b - t + 1, col);
}

static void sunPic(Canvas& c, float x, float y, float s) {
  c.disc(x, y, 0.21f * s, SUN);
  for (int i = 0; i < 8; i++) {
    float a = i * (float)M_PI / 4, q = sinf(a), w = cosf(a);
    c.line(x + q * 0.32f * s, y + w * 0.32f * s, x + q * 0.42f * s, y + w * 0.42f * s, s * 0.065f + 0.6f, SUN);
  }
}

static void crescent(Canvas& c, float x, float y, float r, Col col, Col behind) {
  c.disc(x, y, r, col);
  c.disc(x + r * 0.55f, y - r * 0.35f, r * 0.85f, behind);
}

// s is the size of the picture in pixels
static void weatherPic(Canvas& c, uint8_t cond, bool day, float x, float y, float s, Col behind) {
  if (!c.sees((int)(y - s), (int)(y + s))) return;
  if (cond == CD_CLEAR) {
    if (day) sunPic(c, x, y, s);
    else crescent(c, x, y, s * 0.32f, SUN, behind);
    return;
  }
  if (cond == CD_PARTLY) {
    if (day) sunPic(c, x + 0.16f * s, y - 0.14f * s, s * 0.8f);
    else crescent(c, x + 0.20f * s, y - 0.18f * s, s * 0.22f, SUN, behind);
    cloud(c, x - 0.05f * s, y + 0.13f * s, s * 0.9f, CLOUD);
    return;
  }
  bool wet = cond != CD_CLOUDY;
  if (cond == CD_CLOUDY) cloud(c, x + 0.14f * s, y - 0.12f * s, s * 0.7f, mix(CLOUD, behind, 120));
  cloud(c, x - 0.02f * s, y - (wet ? 0.14f : -0.06f) * s, s, CLOUD);
  float w = s * 0.05f + 0.8f, yb = y + 0.18f * s;
  switch (cond) {
    case CD_FOG:
      for (int i = 0; i < 2; i++)
        c.line(x - (0.32f - i * 0.1f) * s, yb + i * 0.13f * s, x + (0.38f - i * 0.12f) * s, yb + i * 0.13f * s, w, DIM);
      break;
    case CD_DRIZZLE:
    case CD_RAIN:
      for (int i = 0; i < 3; i++) {
        float dx = x + (i - 1) * 0.22f * s, len = cond == CD_RAIN ? 0.20f : 0.09f;
        c.line(dx + 0.04f * s, yb, dx + (0.04f - len * 0.4f) * s, yb + len * s, w, COOL);
      }
      break;
    case CD_SNOW:
      for (int i = 0; i < 3; i++) c.disc(x + (i - 1) * 0.22f * s, yb + (i == 1 ? 0.16f : 0.05f) * s, 0.045f * s + 0.7f, TEXT);
      break;
    case CD_STORM:
      c.tri(x + 0.08f * s, yb - 0.10f * s, x - 0.12f * s, yb + 0.12f * s, x + 0.04f * s, yb + 0.10f * s, SUN);
      c.tri(x - 0.04f * s, yb + 0.06f * s, x + 0.14f * s, yb + 0.05f * s, x - 0.08f * s, yb + 0.30f * s, SUN);
      break;
  }
}

// The moon as it looks at this age. South of the equator it is upside down.
static void moonPic(Canvas& c, float cx, float cy, float r, float age, bool south) {
  static const struct { float x, y, r; } SEA[] = {
    {-0.35f, -0.35f, 0.30f}, {0.18f, -0.42f, 0.22f}, {0.42f, -0.12f, 0.24f}, {-0.50f, 0.08f, 0.26f},
    {-0.18f, 0.38f, 0.20f}, {0.62f, -0.38f, 0.12f}, {0.55f, 0.18f, 0.14f}};
  const Col lit = rgb(0xF3EEDC), sea = rgb(0xBDB7A6), dark = mix(BG, DIM, 70);
  bool waxing = age < 180;
  float k = cosf(age * (float)M_PI / 180);  // the edge between day and night, as a share of the half-width
  for (int y = (int)floorf(cy - r - 1); y <= (int)ceilf(cy + r + 1); y++) {
    if (!c.sees(y, y)) continue;
    float dy = y - cy;
    for (int x = (int)floorf(cx - r - 1); x <= (int)ceilf(cx + r + 1); x++) {
      float dx = x - cx, d = sqrtf(dx * dx + dy * dy), cov = r + 0.5f - d;
      if (cov <= 0) continue;
      float ux = south ? -dx : dx, uy = south ? -dy : dy;
      float half = sqrtf(fmaxf(r * r - dy * dy, 0));
      float s = waxing ? ux - k * half : -ux - k * half;  // > 0 is lit
      float l = s + 0.5f;
      l = l < 0 ? 0 : l > 1 ? 1 : l;
      Col col = lit;
      if (l > 0) {
        float m = 0;
        for (auto& e : SEA) {
          float ex = ux / r - e.x, ey = uy / r - e.y, q = 1 - sqrtf(ex * ex + ey * ey) / e.r;
          if (q > 0) m = fmaxf(m, fminf(q * 2.5f, 1));
        }
        col = mix(lit, sea, (int)(m * 200));
      }
      c.blend(x, y, mix(dark, col, (int)(l * 255)), cov >= 1 ? 255 : (int)(cov * 255));
    }
  }
}

static void bell(Canvas& c, float x, float y, float s, Col col) {
  // dome and body as one shape, so the sides are smooth and both alike
  const float r = 0.26f * s, top = y - 0.12f * s, rim = y + 0.22f * s;
  for (int py = (int)floorf(top - r); py <= (int)rim; py++) {
    if (!c.sees(py, py)) continue;
    float dy = py - top, t = dy / (rim - top), w = r + 0.05f * s * t * t;  // wider towards the rim
    for (int px = (int)floorf(x - w - 1); px <= (int)ceilf(x + w + 1); px++) {
      float dx = fabsf(px - x), in = dy < 0 ? r - sqrtf(dx * dx + dy * dy) : w - dx;
      if (in > -0.5f) c.blend(px, py, col, in >= 0.5f ? 255 : (int)((in + 0.5f) * 255));
    }
  }
  c.line(x - 0.36f * s, y + 0.22f * s, x + 0.36f * s, y + 0.22f * s, 0.11f * s, col);
  c.disc(x, y + 0.38f * s, 0.09f * s, col);
}

static void hourglass(Canvas& c, float x, float y, float s, Col col) {
  float h = 0.42f * s, w = 0.30f * s;
  c.tri(x - w, y - h, x + w, y - h, x, y + 0.04f * s, col);
  c.tri(x - w, y + h, x + w, y + h, x, y - 0.04f * s, col);
  c.line(x - w, y - h, x + w, y - h, 1.8f, col);
  c.line(x - w, y + h, x + w, y + h, 1.8f, col);
}

static void stopwatchPic(Canvas& c, float x, float y, float s, Col col) {
  const float r = 0.36f * s, w = 0.10f * s, cy = y + 0.08f * s;
  c.ring(x, cy, r, w, col);
  c.line(x - 0.11f * s, y - 0.44f * s, x + 0.11f * s, y - 0.44f * s, w, col);
  c.line(x, y - 0.42f * s, x, cy - r, w, col);
  c.line(x + 0.30f * s, y - 0.26f * s, x + 0.36f * s, y - 0.32f * s, w, col);
  c.line(x, cy, x + 0.13f * s, cy - 0.15f * s, w, col);
}

static void globe(Canvas& c, float x, float y, float r, float w, Col col) {
  c.ring(x, y, r, w, col);
  c.line(x - r + w / 2, y, x + r - w / 2, y, w * 0.8f, col);
  const float h = r - w / 2;
  for (int side = -1; side <= 1; side += 2) {  // a circle of longitude
    float px = x, py = y - h;
    for (int i = 1; i <= 10; i++) {
      const float a = i * (float)M_PI / 10, nx = x + side * 0.45f * r * sinf(a), ny = y - h * cosf(a);
      c.line(px, py, nx, ny, w * 0.8f, col);
      px = nx;
      py = ny;
    }
  }
}

static void navIcon(Canvas& c, int i, float x, float y, Col col, Col behind) {
  switch (i) {
    case SC_HOME:
      c.ring(x, y, 8, 2.2f, col);
      c.line(x, y, x, y - 4.5f, 2, col);
      c.line(x, y, x + 3.5f, y + 1.5f, 2, col);
      break;
    case SC_WEATHER: cloud(c, x - 1, y + 1, 25, col); break;
    case SC_SKY: crescent(c, x - 1, y, 8.5f, col, behind); break;
    case SC_TIMER: hourglass(c, x, y, 21, col); break;
    case SC_ALARMS: bell(c, x, y - 0.5f, 21, col); break;
    case SC_MARKETS:
      c.line(x - 9, y + 5, x - 3, y - 1, 2.2f, col);
      c.line(x - 3, y - 1, x + 2, y + 3, 2.2f, col);
      c.line(x + 2, y + 3, x + 9, y - 6, 2.2f, col);
      break;
    case SC_STOPWATCH: stopwatchPic(c, x, y, 22, col); break;
    case SC_WORLD: globe(c, x, y, 9, 1.9f, col); break;
  }
}

static void navBar(Canvas& c, Frame& f) {
  const uint16_t scr = f.cfg->screens();
  const int n = __builtin_popcount(scr);
  if (n == 1 && gUi.mode == MD_SCREENS) return;  // only Home is left
  for (int j = 0, k = 0; j < BAR_ICONS; j++) {
    const int i = f.cfg->icon(j);
    if (!(scr >> i & 1)) continue;
    int x0 = k * SCR_W / n, x1 = (k + 1) * SCR_W / n, cx = (x0 + x1) / 2;
    k++;
    bool on = i == gUi.screen && gUi.mode != MD_CAL;
    const int free = x1 - x0 - (n > 6 ? 4 : 10), pw = free < 54 ? free : 54;
    if (on) c.roundRect(cx - pw / 2, 208, pw, 29, 10, CARD);
    if (i == SC_HOME && !on && f.cfg->timeAll && f.clockOk) {
      char b[12];
      fmtClock(b, sizeof(b), *f.cfg, f.tm.tm_hour, f.tm.tm_min, false);
      c.text(F16, b, cx + 1, 216, TEXT, CENTER);
    } else navIcon(c, i, cx, 222, on ? ACC : DIM, on ? CARD : BG);
    zone(c, x0, 204, x1 - x0, 36, A_NAV, i);
  }
}

// Price line, with yesterday's close as a dotted line
static void spark(Canvas& c, const Quote& q, int x, int y, int w, int h, float lw, bool fill) {
  if (!c.sees(y - 2, y + h + 2) || q.n < 2) return;
  float lo = q.prev, hi = q.prev;
  for (int i = 0; i < q.n; i++) {
    lo = fminf(lo, q.close[i]);
    hi = fmaxf(hi, q.close[i]);
  }
  if (hi - lo < hi * 0.0005f) { hi += hi * 0.0005f; lo -= lo * 0.0005f; }
  auto Y = [&](float v) { return y + (hi - v) / (hi - lo) * h; };
  Col col = quoteChange(q) >= 0 ? UP : DOWN;
  int base = (int)lroundf(Y(q.prev));
  for (int i = 0; i < w; i += 4) c.rect(x + i, base, 2, 1, DIM);
  float px = 0, py = 0;
  for (int i = 0; i < q.n; i++) {
    float nx = x + (w - 1) * q.span * i / (q.n - 1), ny = Y(q.close[i]);
    if (i) {
      if (fill)
        for (int k = (int)ceilf(px); k < nx; k++) {
          int t = (int)(py + (ny - py) * (k - px) / (nx - px));
          c.vfade(k, t, y + h - t, col, 70);
        }
      c.line(px, py, nx, ny, lw, col);
    }
    px = nx;
    py = ny;
  }
}

static int change(Canvas& c, const Quote& q, int x, int y, const Font& f, Align al) {
  char b[16];
  float p = quotePct(q);
  snprintf(b, sizeof(b), "%+.2f%%", p);
  return c.text(f, b, x, y, p > 0.004f ? UP : p < -0.004f ? DOWN : DIM, al);
}

static void hint(Canvas& c, int x, int y, int w, const char* a, const char* b, Col col) {
  c.textFit(F13, a, x, y, w, col, CENTER);
  if (b) c.textFit(F13, b, x, y + 17, w, col, CENTER);
}

static void settingsUrl(const Frame& f, char* b, int n) {
  snprintf(b, n, "http://%s.local", f.cfg->hostname);
}

// ---- home ----

static float timerShare(Frame& f) {  // 1 = all of it left
  Timer& t = *f.timer;
  float v = t.state == TM_IDLE ? 1 : t.left(f.ms) / (t.totalS * 1000.0f);
  return v > 1 ? 1 : v;
}

// ---- cards on Home: x and W are the left edge and width of the contents ----

static void weatherCard(Canvas& c, Frame& f, int x, int Y, int W) {
  const Settings& s = *f.cfg;
  char b[24];
  if (!f.wx.ts) {
    hint(c, x + W / 2, Y + 22, W - 8, s.locSet ? "Weather" : "Set your", s.locSet ? (f.wxFailed ? "no data" : "loading\xE2\x80\xA6") : "location", DIM);
    return;
  }
  fmtTemp(b, sizeof(b), s, f.wx.temp);
  int free = W - textWidth(F22, b) - 16, pic = free < 36 ? free : 36;  // smaller next to "-22°"
  weatherPic(c, f.wx.cond, f.wx.day, x + 7 + pic / 2, Y + 24, pic, CARD);
  c.text(F22, b, x + W - 8, Y + 15, TEXT, RIGHT);
  if (!f.wx.nDays) return;
  char hi[8], lo[8];
  fmtTemp(hi, sizeof(hi), s, f.wx.days[0].hi);
  fmtTemp(lo, sizeof(lo), s, f.wx.days[0].lo);
  snprintf(b, sizeof(b), "%s / %s", hi, lo);
  c.text(F13, b, x + W / 2, Y + 53, DIM, CENTER);
}

static void skyCard(Canvas& c, Frame& f, int x, int Y, int W) {
  if (!f.clockOk) return;
  const Settings& s = *f.cfg;
  char b[40], d[24];
  const int mid = x + W / 2, right = x + W - 6;
  moonPic(c, x + 22, Y + 24, 13, f.sky.moon, s.lat < 0);
  const SunTimes& u = f.sky.sun;
  if (!s.locSet) {
    snprintf(b, sizeof(b), "%d%%", (int)lroundf(moonLit(f.sky.moon) * 100));
    c.text(F16, b, right, Y + 18, TEXT, RIGHT);
    const char* n = moonName(f.sky.moon);  // "Waning gibbous" is too wide, the picture shows the rest
    bool wax = !strncmp(n, "Waxing ", 7), wane = !strncmp(n, "Waning ", 7);
    c.textFit(F13, wax ? "Waxing" : wane ? "Waning" : n, mid, Y + 53, W - 8, DIM, CENTER);
  } else if (u.kind != SUN_NORMAL) {
    c.text(F13, u.kind == SUN_ALWAYS_UP ? "Sun up" : "Sun down", mid, Y + 45, TEXT, CENTER);
    c.text(F13, "all day", mid, Y + 58, DIM, CENTER);
  } else {
    bool rise = f.now < u.rise, set = !rise && f.now < u.set;
    time_t t = rise ? u.rise : set ? u.set : u.rise;  // after sunset: about the same time tomorrow
    fmtTime(b, sizeof(b), s, t, false);
    c.text(F16, b, right, Y + 18, TEXT, RIGHT);
    if (rise || set) {
      fmtIn(d, sizeof(d), t - f.now);
      snprintf(b, sizeof(b), "%s %s", rise ? "Rise" : "Set", d);
    } else snprintf(b, sizeof(b), "Sunrise");
    c.textFit(F13, b, mid, Y + 53, W - 8, DIM, CENTER);
  }
}

static int tickerList(const Settings& s, int* out, bool home = false) {  // home: only those shown there
  int n = 0;
  for (int i = 0; i < MAX_TICKERS; i++)
    if (home ? s.onHome(i) : s.tickers[i].symbol[0] != 0) out[n++] = i;
  return n;
}

static void marketCard(Canvas& c, Frame& f, int x, int Y, int W) {  // one ticker at a time
  const Settings& s = *f.cfg;
  int used[MAX_TICKERS], n = tickerList(s, used, true);
  if (!n) {
    hint(c, x + W / 2, Y + 22, W - 8, "No", "watchlist", DIM);
    return;
  }
  int i = used[f.ms / 6000 % n];
  const Quote& q = f.q[i];
  if (!q.ts) {
    c.textFit(F13, tickerName(s.tickers[i]), x + 8, Y + 10, W - 16, DIM);
    c.text(F13, f.quoteFailed ? "no data" : "loading\xE2\x80\xA6", x + 8, Y + 30, DIM);
    return;
  }
  char b[24];
  int cw = change(c, q, x + W - 6, Y + 10, F13, RIGHT);
  c.textFit(F13, tickerName(s.tickers[i]), x + 6, Y + 10, W - 16 - cw, DIM);
  fmtPrice(b, sizeof(b), q.price);
  c.text(F16, b, x + 8, Y + 27, TEXT);
  spark(c, q, x + 8, Y + 48, W - 16, 16, 1.6f, false);
}

// The time in a city, and how far off that is: "+5 h", "Tomorrow, +14 h"
static bool cityTime(const Frame& f, const WorldClock& w, struct tm* t, char* sub, int n, bool longDay) {
  int32_t off;
  if (!w.name[0] || !tzOffset(w.tz, f.now, &off)) return false;
  const time_t there = f.now + off;
  gmtime_r(&there, t);
  const long day = dayNumber(t->tm_year + 1900, t->tm_mon, t->tm_mday) - dayNumber(f.tm.tm_year + 1900, f.tm.tm_mon, f.tm.tm_mday);
  const int diff = (off - localOffset(f.tm, f.now)) / 60, a = abs(diff);
  char d[24], wd[6];
  if (!diff) snprintf(d, sizeof(d), "Same time");
  else if (a % 60) snprintf(d, sizeof(d), "%s%d:%02d h", diff < 0 ? "\xE2\x80\x93" : "+", a / 60, a % 60);
  else snprintf(d, sizeof(d), "%s%d h", diff < 0 ? "\xE2\x80\x93" : "+", a / 60);
  strftime(wd, sizeof(wd), "%a", t);
  if (day) snprintf(sub, n, "%s, %s", !longDay ? wd : day > 0 ? "Tomorrow" : "Yesterday", d);
  else snprintf(sub, n, "%s", d);
  return true;
}
static bool dayAt(const struct tm& t) { return t.tm_hour >= 6 && t.tm_hour < 18; }

// The cities take turns, halfway between the changes of the markets
static void worldCard(Canvas& c, Frame& f, int x, int Y, int W) {
  int used[MAX_CLOCKS], n = 0;
  for (int i = 0; i < MAX_CLOCKS; i++)
    if (f.cfg->clocks[i].name[0]) used[n++] = i;
  if (!n || !f.clockOk) {
    hint(c, x + W / 2, Y + 22, W - 8, n ? "Clock" : "No", n ? "not set" : "cities", DIM);
    return;
  }
  const WorldClock& w = f.cfg->clocks[used[(f.ms + 3000) / 6000 % n]];
  struct tm t;
  char b[24], sub[40];
  if (!cityTime(f, w, &t, sub, sizeof(sub), false)) return;
  c.textFit(F13, w.name, x + 8, Y + 10, W - 34, DIM);
  if (dayAt(t)) sunPic(c, x + W - 15, Y + 15, 17);
  else crescent(c, x + W - 15, Y + 15, 5.5f, CLOUD, CARD);
  fmtClock(b, sizeof(b), *f.cfg, t.tm_hour, t.tm_min, false);
  c.text(F22, b, x + 8, Y + 28, TEXT);
  if (!f.cfg->h24) c.text(F13, t.tm_hour < 12 ? "am" : "pm", x + 11 + textWidth(F22, b), Y + 35, DIM);
  if (textWidth(F13, sub) > W - 14) *strrchr(sub, ' ') = 0;  // "Thu, +10:45 h" is a bit too long
  c.textFit(F13, sub, x + 8, Y + 54, W - 14, DIM);
}

// ---- notes: price alerts, rain and dates ----

void notesUpdate(Frame& f) {
  const Settings& s = *f.cfg;
  f.nNotes = 0;
  if (!f.clockOk) return;
  auto add = [&](uint8_t kind, int arg) -> Note& {
    Note& n = f.notes[f.nNotes++];
    n.kind = kind;
    n.arg = arg;
    n.up = false;
    return n;
  };
  char a[24];
  for (int i = 0; s.has(SC_MARKETS) && i < MAX_TICKERS; i++) {
    const PriceHit& h = f.hits[i];
    if (!h.kind || !s.tickers[i].symbol[0]) continue;
    Note& n = add(NT_PRICE, i);
    n.up = h.kind == PH_ABOVE || (h.kind == PH_MOVE && h.value > 0);
    if (h.kind == PH_MOVE) snprintf(a, sizeof(a), "%s %.1f%%", n.up ? "up" : "down", fabsf(h.value));
    else {
      strcpy(a, n.up ? "above " : "below ");
      fmtPrice(a + 6, sizeof(a) - 6, h.value);
    }
    snprintf(n.text, sizeof(n.text), "%s %s", tickerName(s.tickers[i]), a);
  }
  time_t at;
  int r = s.has(SC_WEATHER) && f.ms - f.wx.ts < WX_MAX_AGE_MS ? rainAhead(f.wx, f.now, s.rainPct, &at) : -1;
  if (r >= 0) {
    const uint8_t k = f.wx.hCond[r];
    const char* what = k == CD_SNOW || (k == CD_COUNT && f.wx.hTemp[r] <= 0) ? "Snow" : k == CD_STORM ? "Thunderstorm" : "Rain";
    if (at > f.now) {
      fmtTime(a, sizeof(a), s, at);
      snprintf(add(NT_RAIN, 0).text, sizeof(Note::text), "%s at %s, %d%%", what, a, f.wx.hRain[r]);
    } else snprintf(add(NT_RAIN, 0).text, sizeof(Note::text), "%s soon, %d%%", what, f.wx.hRain[r]);
  }
  if (!s.has(MOD_CALENDAR) || s.dateDays < 0) return;
  uint8_t in[MAX_DATES];
  for (int i = 0; i < MAX_DATES; i++) {
    const DateNote& d = s.dates[i];
    // what comes every week or two is only worth a word on the day before
    bool often = d.repeat == DR_WEEK || d.repeat == DR_2WEEKS;
    int n = d.name[0] ? dateIn(d, f.tm, often && s.dateDays > 1 ? 1 : s.dateDays) : -1;
    in[i] = n < 0 ? 255 : n;
  }
  for (int day = 0; day <= s.dateDays; day++)
    for (int i = 0; i < MAX_DATES && f.nNotes < MAX_NOTES; i++) {
      if (in[i] != day) continue;
      char* t = add(NT_DATE, day).text;
      if (day < 2) snprintf(t, sizeof(Note::text), "%s: %s", day ? "Tomorrow" : "Today", s.dates[i].name);
      else snprintf(t, sizeof(Note::text), "%d days to %s", day, s.dates[i].name);
    }
}

// One at a time, in the middle. y is the top of the letters.
static void noteLine(Canvas& c, Frame& f, int y, int top) {
  int i = f.ms / 6000 % f.nNotes;
  const Note& n = f.notes[i];
  int w = textWidth(F13, n.text);
  if (w > 284) w = 284;
  const int x = (SCR_W - w - 18) / 2 + 7;
  if (n.kind == NT_RAIN) {  // a drop
    c.disc(x, y + 7, 3.6f, COOL);
    c.tri(x, y - 1, x - 3.3f, y + 5.5f, x + 3.3f, y + 5.5f, COOL);
  } else if (n.kind == NT_PRICE) {
    Col k = n.up ? UP : DOWN;
    if (n.up) c.tri(x, y, x - 5.5f, y + 9, x + 5.5f, y + 9, k);
    else c.tri(x, y + 10, x - 5.5f, y + 1, x + 5.5f, y + 1, k);
  } else {  // a calendar page
    c.roundRect(x - 5, y - 1, 11, 12, 2, ACC);
    c.rect(x - 3, y + 3, 7, 6, BG);
  }
  c.textFit(F13, n.text, x + 11, y, 284, TEXT);
  zone(c, 0, top, SCR_W, 28, A_NOTE, i);
}

static void home(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  char b[40], d[24];
  // top line: date, then what is coming up
  if (f.clockOk) {
    strftime(d, sizeof(d), "%A", &f.tm);
    char m[12];
    strftime(m, sizeof(m), "%B", &f.tm);
    snprintf(b, sizeof(b), "%s %d %s", d, f.tm.tm_mday, m);
  } else snprintf(b, sizeof(b), f.wifi ? "Setting the clock\xE2\x80\xA6" : "No Wi-Fi");
  int x = 274;
  const char* pill = nullptr;
  Col pc = ACC;
  uint8_t act = A_NAV;
  int arg = SC_ALARMS;
  char p[24];
  if (f.timer->state != TM_IDLE) {
    fmtLeft(p, sizeof(p), f.timer->left(f.ms));
    pill = p;
    arg = SC_TIMER;
  } else if (f.missed[0]) {
    pill = f.missed;
    pc = DOWN;
    act = A_MISSED;
  } else if (f.watch->run) {
    fmtLeft(p, sizeof(p), f.watch->time(f.ms) / 1000 * 1000);
    pill = p;
    arg = SC_STOPWATCH;
  } else if (f.snoozeAt || f.nextAlarm) {
    time_t t = f.snoozeAt ? f.snoozeAt : f.nextAlarm;
    if (t - f.now < 86400) {
      fmtTime(p, sizeof(p), s, t);
      pill = p;
    }
  }
  int dateW = 258;
  if (pill) {
    int w = textWidth(F13, pill) + 38;
    c.roundRect(x - w, 5, w, 24, 12, CARD);
    if (arg == SC_TIMER || (act == A_MISSED && f.missed[0] == 'T')) hourglass(c, x - w + 15, 17, 14, pc);
    else if (arg == SC_STOPWATCH) stopwatchPic(c, x - w + 15, 16, 16, pc);
    else bell(c, x - w + 15, 16, 15, pc);
    c.text(F13, pill, x - 11, 12, TEXT, RIGHT);
    zone(c, x - w - 4, 0, w + 6, 34, act, arg);
    dateW -= w + 6;
  }
  // a long date gives way to the badge
  if (f.clockOk && textWidth(F16, b) > dateW) {
    char wd[6], mo[6];
    strftime(wd, sizeof(wd), "%a", &f.tm);
    strftime(mo, sizeof(mo), "%b", &f.tm);
    snprintf(b, sizeof(b), "%s %d %s", wd, f.tm.tm_mday, mo);
  }
  c.textFit(F16, b, 10, 11, dateW, f.clockOk || f.wifi ? TEXT : DOWN);
  if (f.clockOk && s.has(MOD_CALENDAR)) zone(c, 0, 0, dateW + 10, 34, A_CAL);
  // settings: three sliders
  for (int i = 0; i < 3; i++) {
    c.line(289, 10 + i * 7, 307, 10 + i * 7, 1.6f, DIM);
    c.disc(i == 1 ? 302 : 294, 10 + i * 7, 2.6f, f.wifi ? DIM : DOWN);
  }
  zone(c, 278, 0, 42, 36, A_INFO);

  // clock
  if (f.clockOk) fmtClock(b, sizeof(b), s, f.tm.tm_hour, f.tm.tm_min, false);
  else snprintf(b, sizeof(b), "--:--");
  // to its right: small seconds on the same line, and am or pm
  bool sec = s.seconds && f.clockOk, half = !s.h24 && f.clockOk;
  int side = sec ? textWidth(F44, "00") + 6 : half ? 28 : 0;
  int w = textWidth(F98, b), x0 = (SCR_W - w - side) / 2;
  // in the middle of its space, or a little up for the timer's bar
  const uint16_t scr = s.screens();
  uint16_t cards = 0;
  for (uint8_t i : s.cardOrder) cards |= 1 << i;
  cards &= scr & CARD_KINDS;
  int tk[MAX_TICKERS];
  if (tickerList(s, tk) && !tickerList(s, tk, true)) cards &= ~(1 << SC_MARKETS);  // a list, but none of it for Home
  // or higher still to make room for a note
  const bool bar = f.timer->state != TM_IDLE, note = f.nNotes > 0;
  const int Y0 = (cards ? 42 : scr == 1 << SC_HOME ? 96 : 79) - (note ? (bar ? 10 : 8) : bar ? 3 : 0);
  c.text(F98, b, x0, Y0, TEXT);
  if (sec) {
    char e[4];
    snprintf(e, sizeof(e), "%02d", f.tm.tm_sec);
    c.text(F44, e, x0 + w + 6, Y0 + F98.cap - F44.cap, DIM);
  }
  if (half) c.text(F16, f.tm.tm_hour < 12 ? "am" : "pm", x0 + w + (sec ? 8 : 3), Y0 + (sec ? 2 : 60), DIM);
  if (bar) {  // what is left of the timer
    c.roundRect(10, Y0 + 78, 300, 5, 2, CARD);
    int l = 300 * timerShare(f);
    c.roundRect(10, Y0 + 78, l < 5 ? 5 : l, 5, 2, f.timer->state == TM_PAUSE ? DIM : ACC);
  }

  // tiles: three fill the width, two are wider, a single one is in the middle
  const int Y = note && bar ? 132 : 128, H = 72, n = __builtin_popcount(cards), cw = n == 3 ? 96 : 148, pad = n == 3 ? 0 : 12, W = cw - 2 * pad;
  if (note) noteLine(c, f, Y0 + (bar ? 86 : 79) + (cards ? 0 : 7), cards ? Y - 28 : Y0 + 80);
  int cx = (SCR_W - n * cw - (n - 1) * 8) / 2 + pad;  // left edge of the card's contents
  for (uint8_t i : s.cardOrder) {
    if (!(cards >> i & 1)) continue;
    c.roundRect(cx - pad, Y, cw, H, 9, CARD);
    zone(c, cx - pad, Y, cw, H, A_NAV, i);
    if (i == SC_WEATHER) weatherCard(c, f, cx, Y, W);
    else if (i == SC_SKY) skyCard(c, f, cx, Y, W);
    else if (i == SC_WORLD) worldCard(c, f, cx, Y, W);
    else marketCard(c, f, cx, Y, W);
    cx += cw + 8;
  }
}

// ---- weather ----

static void weather(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  const Weather& w = f.wx;
  char b[56], a[24];
  if (!w.ts) {
    weatherPic(c, CD_PARTLY, true, 160, 62, 70, BG);
    if (!s.locSet) {
      settingsUrl(f, b, sizeof(b));
      c.text(F16, "Set your location first", 160, 116, TEXT, CENTER);
      c.text(F13, "Open this page on a phone or PC:", 160, 142, DIM, CENTER);
      c.textFit(F16, b, 160, 162, 300, ACC, CENTER);
    } else c.text(F16, !f.wifi ? "No Wi-Fi" : f.wxFailed ? "The forecast isn't available" : "Loading the forecast\xE2\x80\xA6", 160, 124, DIM, CENTER);
    return;
  }
  weatherPic(c, w.cond, w.day, 44, 40, 72, BG);
  fmtTemp(b, sizeof(b), s, w.temp);
  c.text(F44, b, 88, 14, TEXT);
  c.textFit(F16, condName(w.cond), 88, 56, 118, TEXT);
  uint32_t age = f.ms - w.ts;
  if (age > WX_MAX_AGE_MS) {
    snprintf(b, sizeof(b), "%u h old", (unsigned)(age / 3600000));
    c.text(F13, b, 88, 75, DOWN);
  } else c.textFit(F13, s.locName, 88, 75, 118, DIM);
  static const char* const U[] = {"km/h", "mph", "kt", "m/s"};
  static const float K[] = {1, 0.621371f, 0.539957f, 0.277778f};
  static const char* const DIRS[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  const char* names[] = {"Feels", "Humidity", "Wind", "Gusts"};
  for (int i = 0; i < 4; i++) {
    int y = 12 + i * 19;
    if (i == 0) fmtTemp(a, sizeof(a), s, w.feels);
    else if (i == 1) snprintf(a, sizeof(a), "%d%%", w.humidity);
    else if (i == 2) snprintf(a, sizeof(a), "%s %d", DIRS[(int)lroundf(w.dir / 45) & 7], (int)lroundf(w.wind * K[s.windUnit]));
    else snprintf(a, sizeof(a), "%d %s", (int)lroundf(w.gust * K[s.windUnit]), U[s.windUnit]);
    c.text(F13, names[i], 214, y, DIM);
    c.text(F13, a, 312, y, TEXT, RIGHT);
  }

  // next 24 hours: temperature line over the chance of rain or snow
  const int X = 34, W = 270, Y = 104, H = 26;
  c.roundRect(8, 91, 304, 59, 9, CARD);
  if (w.nHours > 2) {
    float lo = w.hTemp[0], hi = lo;
    for (int i = 1; i < w.nHours; i++) { lo = fminf(lo, w.hTemp[i]); hi = fmaxf(hi, w.hTemp[i]); }
    if (hi - lo < 4) { float m = (hi + lo) / 2; hi = m + 2; lo = m - 2; }
    fmtTemp(a, sizeof(a), s, hi);
    c.text(F13, a, X - 1, 97, DIM, RIGHT);
    fmtTemp(a, sizeof(a), s, lo);
    c.text(F13, a, X - 1, 122, DIM, RIGHT);
    float step = (float)W / (w.nHours - 1);
    for (int i = 0; i < w.nHours; i++) {
      int h = w.hRain[i] * 34 / 100, x = X + (int)(i * step) + 4;
      if (w.hRain[i] >= 5) c.rect(x - 4, 134 - h, 8, h, mix(CARD, COOL, 130));
      struct tm t;
      time_t at = w.hour0 + i * 3600;
      localtime_r(&at, &t);
      if (t.tm_hour % 6 == 0 && i > 0 && i < w.nHours - 1) {
        if (s.h24) snprintf(a, sizeof(a), "%02d", t.tm_hour);
        else snprintf(a, sizeof(a), "%d%s", t.tm_hour % 12 ? t.tm_hour % 12 : 12, t.tm_hour < 12 ? "am" : "pm");
        c.text(F13, a, x, 138, DIM, CENTER);
      }
    }
    for (int i = 1; i < w.nHours; i++)
      c.line(X + (i - 1) * step + 4, Y + (hi - w.hTemp[i - 1]) / (hi - lo) * H, X + i * step + 4,
             Y + (hi - w.hTemp[i]) / (hi - lo) * H, 2.2f, ACC);
  }

  // days; in deep frost the numbers are wider and the pictures smaller
  int pic = 30;
  for (int i = 0; i < w.nDays * 2; i++) {
    fmtTemp(a, sizeof(a), s, i & 1 ? w.days[i / 2].hi : w.days[i / 2].lo);
    int free = 58 - textWidth(F13, a) - 3;
    if (free < pic) pic = free;
  }
  for (int i = 0; i < w.nDays; i++) {
    int x = 8 + i * 61;
    struct tm t;
    localtime_r(&w.days[i].t, &t);
    strftime(a, sizeof(a), "%a", &t);
    bool rain = i && w.days[i].rain >= 30;
    if (rain) a[2] = 0;  // "Mo" leaves room for "100%"
    c.text(F13, i ? a : "Today", x + 2, 158, i ? DIM : TEXT);
    if (rain) {
      snprintf(a, sizeof(a), "%d%%", w.days[i].rain);
      c.text(F13, a, x + 57, 158, COOL, RIGHT);
    }
    weatherPic(c, w.days[i].cond, true, x + pic / 2, 186, pic, BG);
    fmtTemp(a, sizeof(a), s, w.days[i].hi);
    c.text(F13, a, x + 58, 175, TEXT, RIGHT);
    fmtTemp(a, sizeof(a), s, w.days[i].lo);
    c.text(F13, a, x + 58, 190, DIM, RIGHT);
  }
}

// ---- sky ----

void skyUpdate(Sky& s, const Settings& c, time_t now) {
  int32_t key = (int32_t)(now / 60) ^ (int32_t)(c.lat * 7919) ^ (int32_t)(c.lon * 104729);
  if (key == s.key) return;
  s.key = key;
  struct tm t;
  localtime_r(&now, &t);
  t.tm_hour = 12;
  t.tm_min = t.tm_sec = 0;
  t.tm_isdst = -1;
  time_t noon = mktime(&t);
  t.tm_hour = 0;
  t.tm_isdst = -1;
  s.midnight = mktime(&t);
  s.sun = sunTimes(c.lat, c.lon, noon);
  for (int i = 0; i <= 48; i++) s.curve[i] = sunAltitude(c.lat, c.lon, s.midnight + i * 1800);
  s.nowAlt = sunAltitude(c.lat, c.lon, now);
  s.moon = moonAge(now);
  if (!s.full || now >= s.full || s.full - now > 30 * 86400) s.full = moonNext(now, 180);
  if (!s.newMoon || now >= s.newMoon || s.newMoon - now > 30 * 86400) s.newMoon = moonNext(now, 0);
}

static void sky(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  const Sky& k = f.sky;
  char b[56], a[24];
  c.roundRect(8, 8, 192, 194, 9, CARD);
  c.roundRect(208, 8, 104, 194, 9, CARD);
  if (!f.clockOk) {
    hint(c, 104, 90, 180, "Waiting for the clock", nullptr, DIM);
    return;
  }
  // sun
  if (!s.locSet) {
    sunPic(c, 104, 66, 60);
    settingsUrl(f, b, sizeof(b));
    hint(c, 104, 112, 180, "Set your location at", nullptr, DIM);
    c.textFit(F13, b, 104, 130, 184, ACC, CENTER);
  } else {
    const int X = 16, W = 176, T = 20, H = 76;
    float lo = 0, hi = 0;
    for (float v : k.curve) { lo = fminf(lo, v); hi = fmaxf(hi, v); }
    if (hi < 8) hi = 8;
    if (lo > -8) lo = -8;
    auto Y = [&](float v) { return T + (hi - v) / (hi - lo) * H; };
    int hor = (int)lroundf(Y(0));
    if (c.sees(T, T + H + 4))
      for (int x = 0; x < W; x++) {
        float p = x * 48.0f / (W - 1);
        int i = p >= 47.99f ? 47 : (int)p;
        float v = k.curve[i] + (k.curve[i + 1] - k.curve[i]) * (p - i);
        if (v > 0) {
          int y = (int)lroundf(Y(v));
          c.vfade(X + x, y, hor - y + 14, SUN, 90);
        }
      }
    c.rect(X, hor, W, 1, DIM);
    for (int i = 0; i < 48; i++) {
      bool up = k.curve[i] + k.curve[i + 1] > 0;
      c.line(X + (W - 1) * i / 48.0f, Y(k.curve[i]), X + (W - 1) * (i + 1) / 48.0f, Y(k.curve[i + 1]), up ? 2.2f : 1.4f, up ? SUN : LINE);
    }
    float sx = X + (W - 1) * (float)(f.now - k.midnight) / 86400, sy = Y(k.nowAlt);
    sx = fminf(fmaxf(sx, X), X + W - 1);
    c.disc(sx, sy, 8, CARD);
    c.disc(sx, sy, 5.5f, k.nowAlt > -0.833f ? SUN : DIM);

    if (k.sun.kind == SUN_NORMAL) {
      c.text(F13, "Sunrise", 18, 110, DIM);
      c.text(F13, "Sunset", 190, 110, DIM, RIGHT);
      const Font& tf = s.h24 ? F22 : F16;
      fmtTime(b, sizeof(b), s, k.sun.rise);
      c.text(tf, b, 18, 127, TEXT);
      fmtTime(b, sizeof(b), s, k.sun.set);
      c.text(tf, b, 190, 127, TEXT, RIGHT);
      int m = (int)((k.sun.set - k.sun.rise + 30) / 60);
      snprintf(b, sizeof(b), "%dh %02dm", m / 60, m % 60);
      c.text(F13, "Daylight", 18, 160, DIM);
      c.text(F13, b, 190, 160, TEXT, RIGHT);
    } else {
      c.text(F16, "The sun stays", 104, 114, TEXT, CENTER);
      c.text(F16, k.sun.kind == SUN_ALWAYS_UP ? "up all day" : "down all day", 104, 134, TEXT, CENTER);
    }
    if (k.sun.dawn && k.sun.dusk) {
      fmtTime(a, sizeof(a), s, k.sun.dawn, false);
      char e[12];
      fmtTime(e, sizeof(e), s, k.sun.dusk, false);
      snprintf(b, sizeof(b), "%s \xE2\x80\x93 %s", a, e);
      c.text(F13, "Twilight", 18, 180, DIM);
      c.text(F13, b, 190, 180, TEXT, RIGHT);
    }
  }
  // moon
  moonPic(c, 260, 50, 32, k.moon, s.lat < 0);
  char name[20];
  strcpy(name, moonName(k.moon));
  char* sp = strchr(name, ' ');
  *sp = 0;
  c.text(F16, name, 260, 94, TEXT, CENTER);
  c.text(F16, sp + 1, 260, 111, TEXT, CENTER);
  snprintf(b, sizeof(b), "%d%% lit", (int)lroundf(moonLit(k.moon) * 100));
  c.text(F13, b, 260, 133, DIM, CENTER);
  bool fullFirst = k.full < k.newMoon;
  for (int i = 0; i < 2; i++) {
    bool full = (i == 0) == fullFirst;
    int y = 160 + i * 20;
    c.disc(222, y + 5, 5, full ? rgb(0xF3EEDC) : mix(BG, DIM, 70));
    if (!full || s.theme == THEME_COUNT - 1) c.ring(222, y + 5, 5, 1, DIM);
    c.text(F13, full ? "Full" : "New", 233, y, DIM);
    fmtDay(b, sizeof(b), full ? k.full : k.newMoon);
    c.text(F13, b, 305, y, TEXT, RIGHT);
  }
}

// ---- timer ----

static void timerScreen(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  Timer& t = *f.timer;
  char b[24];
  uint32_t left = t.left(f.ms);
  float share = timerShare(f);
  c.ring(86, 104, 73, 9, CARD);
  if (share > 0.002f) c.arc(86, 104, 73, 9, 0, 360 * share, t.state == TM_PAUSE ? DIM : ACC);
  fmtLeft(b, sizeof(b), left);
  if (gUi.manual && strlen(b) == 5) {  // hours too, like the arrows
    memmove(b + 2, b, 6);
    memcpy(b, "0:", 2);
  }
  const Font& big = strlen(b) > 5 ? F22 : F44;
  c.text(big, b, 86, 104 - big.cap / 2, gUi.manual ? ACC : TEXT, CENTER);
  zone(c, 14, 50, 144, 108, A_T_MANUAL);
  if (t.state == TM_RUN && f.clockOk) {
    char e[12];
    fmtTime(e, sizeof(e), s, f.now + (left + 999) / 1000, false);
    snprintf(b, sizeof(b), "until %s", e);
    c.text(F13, b, 86, 132, DIM, CENTER);
  } else c.text(F13, t.state == TM_PAUSE ? "Paused" : t.state == TM_RUN ? "Running" : gUi.manual ? "Timer" : "tap to set", 86, 132, DIM, CENTER);

  if (gUi.manual) {
    static const char* const PART[] = {"hour", "min", "sec"};
    for (int i = 0; i < 3; i++) {
      int x = 168 + i * 49;
      c.text(F13, PART[i], x + 23, 10, DIM, CENTER);
      for (int d = -1; d <= 1; d += 2) {  // up, then down
        int y = d < 0 ? 28 : 88;
        button(c, x, y, 46, 54, "", A_T_HOUR + i, -d, false, true);
        c.tri(x + 23, y + 27 + d * 9, x + 11, y + 27 - d * 7, x + 35, y + 27 - d * 7, TEXT);
      }
    }
    button(c, 168, 150, 60, 50, "Back", A_T_MANUAL);
    button(c, 232, 150, 80, 50, t.state == TM_RUN ? "Pause" : t.state == TM_PAUSE ? "Resume" : "Start", A_T_GO, 0, left > 0);
  } else if (t.state == TM_IDLE) {
    for (int i = 0; i < 4; i++) {
      int m = s.presets[i];
      if (m >= 60 && m % 60 == 0) snprintf(b, sizeof(b), "%d h", m / 60);
      else snprintf(b, sizeof(b), "%d min", m);
      int x = 176 + (i & 1) * 70, y = 8 + (i >> 1) * 50;
      bool on = t.setS == m * 60u;
      c.roundRect(x, y, 66, 44, 8, on ? ACC : LINE);
      c.roundRect(x + 2, y + 2, 62, 40, 7, CARD);
      c.text(F16, b, x + 33, y + 16, on ? ACC : TEXT, CENTER);
      zone(c, x, y, 66, 46, A_T_PRESET, i);
    }
    button(c, 176, 108, 66, 40, "\xE2\x80\x93", A_T_ADD, -1, false, true, F22);
    button(c, 246, 108, 66, 40, "+", A_T_ADD, 1, false, true, F22);
    button(c, 176, 154, 136, 46, "Start", A_T_GO, 0, true);
  } else {
    button(c, 176, 8, 136, 56, t.state == TM_RUN ? "Pause" : "Resume", A_T_GO, 0, true);
    button(c, 176, 72, 66, 56, "+1", A_T_ADD, 1);
    button(c, 246, 72, 66, 56, "+5", A_T_ADD, 5);
    button(c, 176, 136, 136, 56, "Cancel", A_T_CANCEL);
  }
}

// ---- stopwatch ----

static void stopwatch(Canvas& c, Frame& f) {
  const Stopwatch& w = *f.watch;
  const uint32_t ms = w.time(f.ms);
  char b[24];
  const bool list = w.laps > 0;
  fmtWatch(b, sizeof(b), ms);
  if (ms < 3600000) {  // like the clock on Home: large, with something small to its right
    char* dot = strchr(b, '.');
    char tenth[4];
    strcpy(tenth, dot);
    *dot = 0;
    const int y = list ? 12 : 38, side = textWidth(F44, tenth), big = textWidth(F98, b), x = (SCR_W - big - side - 3) / 2;
    c.text(F98, b, x, y, TEXT);
    c.text(F44, tenth, x + big + 3, y + F98.cap - F44.cap, DIM);
  } else c.text(F44, b, SCR_W / 2, list ? 32 : 58, TEXT, CENTER);

  if (list) {  // three at a time, the latest first
    const int pages = (w.laps + 2) / 3, page = gUi.laps % pages;
    c.roundRect(8, 92, 304, 56, 9, CARD);
    for (int r = 0; r < 3; r++) {
      const int i = w.laps - 1 - page * 3 - r, y = 99 + r * 16;
      if (i < 0) break;
      snprintf(b, sizeof(b), "Lap %d", i + 1);
      c.text(F13, b, 18, y, DIM);
      fmtWatch(b, sizeof(b), w.lap[i] - (i ? w.lap[i - 1] : 0));
      c.text(F13, b, 146, y, TEXT, RIGHT);
      fmtWatch(b, sizeof(b), w.lap[i]);
      c.text(F13, b, 230, y, DIM, RIGHT);
    }
    if (pages > 1) {
      snprintf(b, sizeof(b), "%d / %d", page + 1, pages);
      button(c, 244, 104, 60, 32, b, A_SW_PAGE, 0, false, false, F13);
    }
  }
  if (w.run) button(c, 8, 154, 148, 46, w.laps < MAX_LAPS ? "Lap" : "List full", A_SW_LAP);
  else if (ms) button(c, 8, 154, 148, 46, "Reset", A_SW_RESET);
  if (w.run || ms) button(c, 164, 154, 148, 46, w.run ? "Stop" : "Resume", A_SW_GO, 0, true);
  else button(c, 8, 154, 304, 46, "Start", A_SW_GO, 0, true);
}

// ---- world clock ----

static void world(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  char b[56];
  int n = 0;
  for (const WorldClock& w : s.clocks) n += w.name[0] != 0;
  if (!n || !f.clockOk) {
    globe(c, 160, 62, 32, 3, LINE);
    if (n) { hint(c, 160, 116, 300, "Waiting for the clock", nullptr, DIM); return; }
    settingsUrl(f, b, sizeof(b));
    c.text(F16, "No cities yet", 160, 114, DIM, CENTER);
    c.text(F13, "Add them on the settings page:", 160, 140, DIM, CENTER);
    c.textFit(F13, b, 160, 158, 300, ACC, CENTER);
    return;
  }
  const bool big = n <= 4;  // two lines of text next to large digits
  int H = (196 - (n - 1) * 4) / n;
  if (H > 58) H = 58;
  int y = 4 + (200 - n * H - (n - 1) * 4) / 2;
  for (const WorldClock& w : s.clocks) {
    struct tm t;
    char sub[40];
    if (!cityTime(f, w, &t, sub, sizeof(sub), big)) continue;
    c.roundRect(8, y, 304, H, 9, CARD);
    const int mid = y + H / 2;
    if (dayAt(t)) sunPic(c, 29, mid, big ? 28 : 22);
    else crescent(c, 28, mid, big ? 8 : 6.5f, CLOUD, CARD);
    // the time
    int right = 302;
    if (!s.h24) {
      c.text(F13, t.tm_hour < 12 ? "am" : "pm", right, mid + (big ? 33 : 17) / 2 - 9, DIM, RIGHT);
      right -= 24;
    }
    fmtClock(b, sizeof(b), s, t.tm_hour, t.tm_min, false);
    const Font& tf = big ? F44 : F22;
    c.text(tf, b, right, mid - tf.cap / 2, TEXT, RIGHT);
    const int room = right - textWidth(tf, b) - 8 - 50;
    if (big) {
      c.textFit(F16, w.name, 50, mid - 15, room, TEXT);
      c.textFit(F13, sub, 50, mid + 5, room, DIM);
    } else {
      const int sw = textWidth(F13, sub), nw = room - sw - 8 > 60 ? room - sw - 8 : 60;
      const int used = c.textFit(F16, w.name, 50, mid - 6, nw, TEXT);
      c.textFit(F13, sub, 50 + room, mid - 5, room - used - 8, DIM, RIGHT);
    }
    y += H + 4;
  }
}

// ---- alarms ----

static void alarms(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  char b[48], a[24];
  c.text(F16, "Alarms", 10, 12, TEXT);
  int n = 0;
  for (const Alarm& x : s.alarms) n += x.used;
  time_t nx = f.snoozeAt ? f.snoozeAt : f.nextAlarm;
  if (nx) {
    fmtIn(a, sizeof(a), nx - f.now);
    snprintf(b, sizeof(b), "%s in %s", f.snoozeAt ? "again" : "next", a);
    c.text(F13, b, 78, 14, DIM);
  }
  if (n < MAX_ALARMS) button(c, 248, 3, 64, 30, "Add", A_AL_NEW, 0, n == 0);
  if (!n) {
    bell(c, 160, 90, 60, LINE);
    c.text(F16, "No alarms yet", 160, 134, DIM, CENTER);
    return;
  }
  int row = 0;
  for (int i = 0; i < MAX_ALARMS; i++) {
    const Alarm& x = s.alarms[i];
    if (!x.used) continue;
    int y = 38 + row++ * 33;
    c.roundRect(8, y, 304, 31, 8, CARD);
    fmtClock(b, sizeof(b), s, x.hour, x.minute, true);
    int w = c.text(F22, b, 18, y + 7, x.on ? TEXT : DIM);
    (void)w;
    int tx = s.h24 ? 94 : 126;
    alarmDaysText(x.days, a, sizeof(a));
    if (x.label[0]) snprintf(b, sizeof(b), "%s \xC2\xB7 %s", x.label, a);
    else snprintf(b, sizeof(b), "%s", a);
    c.textFit(F13, b, tx, y + 11, 250 - tx, DIM);
    // switch
    c.roundRect(262, y + 6, 38, 19, 9, x.on ? ACC : LINE);
    c.disc(x.on ? 290 : 271.5f, y + 15, 6.5f, x.on ? CARD : DIM);
    zone(c, 8, y - 1, 242, 33, A_AL_EDIT, i);
    zone(c, 250, y - 1, 70, 33, A_AL_TOGGLE, i);
  }
}

static void calendar(Canvas& c, Frame& f) {
  const Month m = monthAt(f.tm.tm_year + 1900, f.tm.tm_mon + gUi.month);
  struct tm t = {};
  t.tm_mon = m.month;
  char b[64], n[12];
  strftime(n, sizeof(n), "%B", &t);
  if (gUi.day && gUi.day <= m.days) {  // what a marked day is
    static const char* const WD[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    snprintf(b, sizeof(b), "%s %d %s", WD[(m.first + gUi.day - 1) % 7], gUi.day, n);
    c.text(F13, b, 160, 6, DIM, CENTER);
    int o = 0;
    for (const DateNote& d : f.cfg->dates)
      if (o < (int)sizeof(b) && dateOn(d, m.year, m.month, gUi.day)) o += snprintf(b + o, sizeof(b) - o, "%s%s", o ? ", " : "", d.name);
    c.textFit(textWidth(F16, b) <= 182 ? F16 : F13, b, 160, 23, 182, ACC, CENTER);
  } else {
    snprintf(b, sizeof(b), "%s %d", n, m.year);
    c.text(F16, b, 160, 14, TEXT, CENTER);
  }
  zone(c, 68, 0, 184, 38, A_CAL_NOW);
  for (int d = -1; d <= 1; d += 2) {
    int x = d < 0 ? 8 : 256;
    button(c, x, 4, 56, 34, "", A_CAL_STEP, d, false, true);
    c.line(x + 28 - d * 4, 13, x + 28 + d * 4, 21, 2.6f, TEXT);
    c.line(x + 28 + d * 4, 21, x + 28 - d * 4, 29, 2.6f, TEXT);
  }
  for (int i = 0; i < 7; i++) {
    char l[2] = {"SMTWTFS"[i], 0};
    c.text(F13, l, 28 + i * 44, 45, DIM, CENTER);
  }
  for (int i = 0; i < m.days; i++) {
    int k = m.first + i, x = 28 + k % 7 * 44, y = 72 + k / 7 * 24;
    bool today = gUi.month == 0 && i + 1 == f.tm.tm_mday;
    if (today) c.disc(x, y, 12.5f, ACC);
    if (i + 1 == gUi.day) c.ring(x, y, 12.5f, 1.6f, today ? TEXT : ACC);
    bool marked = false;
    for (const DateNote& d : f.cfg->dates) marked |= dateOn(d, m.year, m.month, i + 1);
    if (marked) c.disc(x + 15, y - 5, 2.6f, ACC);
    snprintf(b, sizeof(b), "%d", i + 1);
    c.text(F16, b, x, y - F16.cap / 2, today ? BG : k % 7 == 0 || k % 7 == 6 ? DIM : TEXT, CENTER);
  }
  zone(c, 0, 42, SCR_W, 160, A_CAL_DAY);
}

// The marked day under the finger, 0 = none
static int dayAt(const Frame& f, int x, int y) {
  const Month m = monthAt(f.tm.tm_year + 1900, f.tm.tm_mon + gUi.month);
  int best = 0, far = 24 * 24;
  for (int i = 0; i < m.days; i++) {
    int k = m.first + i, dx = 28 + k % 7 * 44 - x, dy = 72 + k / 7 * 24 - y;
    if (dx * dx + dy * dy >= far) continue;
    for (const DateNote& d : f.cfg->dates)
      if (dateOn(d, m.year, m.month, i + 1)) {
        best = i + 1;
        far = dx * dx + dy * dy;
      }
  }
  return best;
}

// The time on screens without the icon bar
static void titleTime(Canvas& c, Frame& f) {
  if (!f.cfg->timeAll || !f.clockOk) return;
  char b[12];
  fmtClock(b, sizeof(b), *f.cfg, f.tm.tm_hour, f.tm.tm_min, false);
  c.text(F13, b, 172, 14, DIM, CENTER);
}

static void editAlarm(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  const Alarm& d = gUi.draft;
  char b[24];
  backArrow(c, 18, 18);
  c.text(F16, s.alarms[gUi.sel].used ? "Edit alarm" : "New alarm", 32, 12, TEXT);
  zone(c, 0, 0, 160, 38, A_BACK);
  if (s.alarms[gUi.sel].used) button(c, 232, 3, 80, 32, "Delete", A_E_DELETE);
  titleTime(c, f);
  if (s.h24) snprintf(b, sizeof(b), "%02d", d.hour);
  else snprintf(b, sizeof(b), "%d", d.hour % 12 ? d.hour % 12 : 12);
  button(c, 8, 48, 44, 56, "\xE2\x80\x93", A_E_HOUR, -1, false, true, F22);
  c.text(F44, b, 79, 60, TEXT, CENTER);
  button(c, 107, 48, 44, 56, "+", A_E_HOUR, 1, false, true, F22);
  c.text(F44, ":", 160, 58, DIM, CENTER);
  snprintf(b, sizeof(b), "%02d", d.minute);
  button(c, 169, 48, 44, 56, "\xE2\x80\x93", A_E_MIN, -1, false, true, F22);
  c.text(F44, b, 240, 60, TEXT, CENTER);
  button(c, 268, 48, 44, 56, "+", A_E_MIN, 1, false, true, F22);

  alarmDaysText(d.days, b, sizeof(b));
  if (!s.h24) {
    char e[40];
    snprintf(e, sizeof(e), "%s \xC2\xB7 %s", d.hour < 12 ? "am" : "pm", b);
    c.textFit(F13, e, 160, 117, 300, DIM, CENTER);
  } else c.textFit(F13, b, 160, 117, 300, DIM, CENTER);
  for (int i = 0; i < 7; i++) {
    int x = 8 + i * 44;
    bool on = d.days & (1 << i);
    c.roundRect(x, 136, 40, 38, 8, on ? ACC : LINE);
    char l[2] = {"SMTWTFS"[i], 0};
    c.text(F16, l, x + 20, 149, on ? BG : TEXT, CENTER);
    zone(c, x - 2, 134, 44, 42, A_E_DAY, i);
  }
  button(c, 8, 186, 304, 46, "Save", A_E_SAVE, 0, true);
}

// ---- markets ----

static void markets(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  char b[56];
  int idx[MAX_TICKERS], n = tickerList(s, idx), pages = (n + 3) / 4;
  c.text(F16, "Markets", 10, 12, TEXT);
  if (!n) {
    settingsUrl(f, b, sizeof(b));
    c.text(F16, "No watchlist yet", 160, 90, DIM, CENTER);
    c.text(F13, "Add symbols on the settings page:", 160, 116, DIM, CENTER);
    c.textFit(F13, b, 160, 134, 300, ACC, CENTER);
    return;
  }
  if (gUi.page >= pages) gUi.page = 0;
  uint32_t newest = 0;
  bool any = false;
  for (int i = 0; i < n; i++) {
    const Quote& q = f.q[idx[i]];
    if (q.ts && (!any || (int32_t)(q.ts - newest) > 0)) { newest = q.ts; any = true; }
  }
  if (any) {
    unsigned m = (f.ms - newest) / 60000;
    if (m < 1) snprintf(b, sizeof(b), "updated just now");
    else if (m < 120) snprintf(b, sizeof(b), "updated %u min ago", m);
    else snprintf(b, sizeof(b), "updated %u h ago", m / 60);
  } else snprintf(b, sizeof(b), !f.wifi ? "no Wi-Fi" : f.quoteFailed ? "no data" : "loading\xE2\x80\xA6");
  c.text(F13, b, 84, 14, f.wifi && !f.quoteFailed ? DIM : DOWN);
  if (pages > 1) {
    snprintf(b, sizeof(b), "%d / %d", gUi.page + 1, pages);
    button(c, 256, 3, 56, 28, b, A_MPAGE, 0, false, false, F13);
  }
  for (int r = 0; r < 4 && gUi.page * 4 + r < n; r++) {
    int i = idx[gUi.page * 4 + r], y = 36 + r * 42;
    const Quote& q = f.q[i];
    c.roundRect(8, y, 304, 39, 8, CARD);
    zone(c, 8, y - 1, 304, 42, A_QUOTE, i);
    c.textFit(F16, tickerName(s.tickers[i]), 18, y + 6, 92, TEXT);
    if (!q.ts) {
      c.text(F13, any ? "not found" : "\xE2\x80\xA6", 18, y + 24, DIM);
      continue;
    }
    bool open = quoteOpen(q, f.now);
    c.disc(22, y + 28.5f, 3, open ? UP : LINE);
    c.text(F13, open ? "Open" : "Closed", 30, y + 24, DIM);
    spark(c, q, 118, y + 7, 88, 25, 1.8f, false);
    fmtPrice(b, sizeof(b), q.price);
    c.text(F16, b, 302, y + 6, TEXT, RIGHT);
    change(c, q, 302, y + 24, F13, RIGHT);
  }
}

static void quoteDetail(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  const Ticker& t = s.tickers[gUi.sel];
  const Quote& q = f.q[gUi.sel];
  char b[40], a[24];
  backArrow(c, 18, 18);
  int w = c.textFit(F16, tickerName(t), 32, 12, 110, TEXT);
  if (strcmp(tickerName(t), t.symbol)) c.textFit(F13, t.symbol, 32 + w + 8, 14, 110, DIM);
  zone(c, 0, 0, SCR_W, 204, A_BACK);
  if (!q.ts) {
    c.text(F16, "No price for this symbol", 160, 96, DIM, CENTER);
    return;
  }
  bool open = quoteOpen(q, f.now);
  c.disc(262, 18, 3.5f, open ? UP : LINE);
  c.text(F13, open ? "Open" : "Closed", 312, 13, DIM, RIGHT);
  fmtPrice(b, sizeof(b), q.price);
  w = c.text(F44, b, 10, 38, TEXT);
  c.text(F13, q.currency, 14 + w, 60, DIM);
  float ch = quoteChange(q);
  fmtPrice(a, sizeof(a), ch);
  snprintf(b, sizeof(b), "%s%s", ch > 0 ? "+" : "", a);
  c.text(F16, b, 312, 40, ch > 0 ? UP : ch < 0 ? DOWN : DIM, RIGHT);
  change(c, q, 312, 59, F16, RIGHT);

  c.roundRect(8, 82, 304, 74, 9, CARD);
  spark(c, q, 16, 90, 288, 58, 2.2f, true);
  // day and 52-week ranges
  const float LO[] = {q.lo, q.lo52}, HI[] = {q.hi, q.hi52};
  static const char* const NAME[] = {"Today", "52 weeks"};
  for (int i = 0; i < 2; i++) {
    int y = 166 + i * 20;
    c.text(F13, NAME[i], 10, y, DIM);
    fmtPrice(b, sizeof(b), LO[i]);
    c.text(F13, b, 142, y, TEXT, RIGHT);
    fmtPrice(b, sizeof(b), HI[i]);
    c.text(F13, b, 312, y, TEXT, RIGHT);
    c.roundRect(152, y + 3, 92, 4, 2, LINE);
    float p = HI[i] > LO[i] ? (q.price - LO[i]) / (HI[i] - LO[i]) : 0.5f;
    p = p < 0 ? 0 : p > 1 ? 1 : p;
    c.disc(154 + p * 88, y + 5, 4, ACC);
  }
}

// ---- info, ringing, night ----

static void info(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  char b[64];
  backArrow(c, 18, 18);
  c.text(F16, "Settings", 32, 12, TEXT);
  titleTime(c, f);
  c.text(F13, FW_NAME " " FW_VERSION, 312, 14, DIM, RIGHT);
  zone(c, 0, 0, 200, 38, A_BACK);
  c.roundRect(8, 40, 304, 88, 9, CARD);
  if (f.wifi) {
    c.text(F13, "Open on a phone or PC on this Wi-Fi:", 160, 50, DIM, CENTER);
    settingsUrl(f, b, sizeof(b));
    c.textFit(F16, b, 160, 69, 296, ACC, CENTER);
    snprintf(b, sizeof(b), "or http://%s", f.ip);
    c.text(F16, b, 160, 89, TEXT, CENTER);
    snprintf(b, sizeof(b), "%s, %d dBm", f.ssid, f.rssi);
    c.textFit(F13, b, 160, 111, 290, DIM, CENTER);
  } else {
    c.text(F16, "Not connected to Wi-Fi", 160, 62, DOWN, CENTER);
    c.text(F13, "It keeps trying. To choose another", 160, 86, DIM, CENTER);
    c.text(F13, "network, tap Wi-Fi setup.", 160, 102, DIM, CENTER);
  }
  c.text(F13, "Brightness", 10, 150, DIM);
  button(c, 100, 136, 56, 40, "\xE2\x80\x93", A_BRIGHT, -1, false, true, F22);
  c.roundRect(166, 153, 80, 6, 3, LINE);
  c.roundRect(166, 153, 6 + 74 * s.brightness / 255, 6, 3, ACC);
  button(c, 256, 136, 56, 40, "+", A_BRIGHT, 1, false, true, F22);
  button(c, 8, 190, 148, 42, "Wi-Fi setup", A_WIFI);
  button(c, 164, 190, 148, 42, "Calibrate touch", A_CALIB);
}

static void ringing(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  char b[32];
  bool alarm = f.ring == RK_ALARM;
  float sw = (f.ms / 250 & 1) ? 3 : -3;
  if (alarm) {
    bell(c, 160 + sw, 32, 46, ACC);
    fmtClock(b, sizeof(b), s, f.tm.tm_hour, f.tm.tm_min, false);
    c.text(F98, b, 160, 62, TEXT, CENTER);
    c.textFit(F16, f.ringLabel, 160, 146, 300, DIM, CENTER);
  } else {
    // One bright colour, to be seen from across the room without sound. The
    // backlight makes it pulse (ui.cpp): changing the colour of the whole
    // screen shows a slanted edge, because the panel can't be kept in step.
    c.rect(0, 0, SCR_W, 162, ACC);
    hourglass(c, 160, 28, 40, BG);
    c.text(F22, "Time's up", 160, 56, BG, CENTER);
    fmtLeft(b, sizeof(b), (f.ms - f.timer->endMs) / 1000 * 1000);  // it rounds up
    c.text(strlen(b) > 5 ? F22 : F44, b, 160, 86, BG, CENTER);
    c.text(F13, "since it ended", 160, 134, BG, CENTER);
  }
  if (alarm) snprintf(b, sizeof(b), "Snooze %d min", s.snoozeMin);
  else snprintf(b, sizeof(b), "1 more min");
  button(c, 8, 170, 180, 62, b, alarm ? A_SNOOZE : A_AGAIN);
  button(c, 196, 170, 116, 62, "Stop", A_STOP, 0, true);
}

static void night(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  const Col red = rgb(0xC83214), low = rgb(0x7A1E0C);
  c.rect(0, 0, SCR_W, SCR_H, 0);
  char b[24];
  if (f.clockOk) fmtClock(b, sizeof(b), s, f.tm.tm_hour, f.tm.tm_min, false);
  else snprintf(b, sizeof(b), "--:--");
  // moves a little every few minutes, so nothing stays in one place all night
  int dx = (int)(f.now / 300 % 5) * 6 - 12, dy = (int)(f.now / 1500 % 3) * 10 - 10;
  c.text(F98, b, 160 + dx, 78 + dy, red, CENTER);
  time_t t = f.snoozeAt ? f.snoozeAt : f.nextAlarm;
  if (t && t - f.now < 86400) {
    fmtTime(b, sizeof(b), s, t);
    int w = textWidth(F16, b);
    bell(c, 160 + dx - w / 2 - 6, 179 + dy, 16, low);
    c.text(F16, b, 160 + dx + 8, 174 + dy, low, CENTER);
  }
}

// ---- everything together ----

void drawFrame(Canvas& c, Frame& f) {
  const Settings& s = *f.cfg;
  usePalette(THEMES[s.theme < THEME_COUNT ? s.theme : 0]);
  if (c.y0 == 0) gZoneCount = 0;
  c.rect(0, 0, SCR_W, SCR_H, BG);
  switch (gUi.mode) {
    case MD_RING: ringing(c, f); return;
    case MD_NIGHT: night(c, f); return;
    case MD_EDIT: editAlarm(c, f); return;
    case MD_INFO: info(c, f); return;
    case MD_QUOTE: quoteDetail(c, f); break;
    case MD_CAL: calendar(c, f); break;
    default:
      switch (gUi.screen) {
        case SC_WEATHER: weather(c, f); break;
        case SC_SKY: sky(c, f); break;
        case SC_TIMER: timerScreen(c, f); break;
        case SC_ALARMS: alarms(c, f); break;
        case SC_MARKETS: markets(c, f); break;
        case SC_STOPWATCH: stopwatch(c, f); break;
        case SC_WORLD: world(c, f); break;
        default: home(c, f); break;
      }
  }
  navBar(c, f);
}

void drawMessage(Canvas& c, uint8_t theme, const char* title, const char* const* lines, int n, int big) {
  usePalette(THEMES[theme < THEME_COUNT ? theme : 0]);
  c.rect(0, 0, SCR_W, SCR_H, BG);
  c.text(F22, title, 160, 28, ACC, CENTER);
  for (int i = 0; i < n; i++)
    if (lines[i]) c.textFit(i == big || i == big + 2 ? F16 : F13, lines[i], 160, 78 + i * 26, 304, i == big || i == big + 2 ? TEXT : DIM, CENTER);
}

void uiGo(uint8_t screen) {
  gUi.mode = MD_SCREENS;
  gUi.manual = false;
  gUi.laps = 0;
  gUi.screen = screen < SC_COUNT && screen != MOD_CALENDAR ? screen : 0;
}

void uiNext(const Settings& s, uint16_t mask) {
  if (gUi.mode != MD_SCREENS) { gUi.mode = MD_SCREENS; return; }
  int at = 0;
  while (at < BAR_ICONS - 1 && s.icon(at) != gUi.screen) at++;
  for (int i = 1; i <= BAR_ICONS; i++) {
    int n = s.icon((at + i) % BAR_ICONS);
    if (mask & (1 << n)) { uiGo(n); return; }
  }
}

static void act(Frame& f, const Zone& z, int x, int y) {
  Settings& s = *f.cfg;
  Timer& t = *f.timer;
  Alarm& d = gUi.draft;
  switch (z.act) {
    case A_NAV:
      // the Markets icon also turns the page
      if (z.arg == SC_MARKETS && gUi.screen == SC_MARKETS && gUi.mode == MD_SCREENS) gUi.page++;
      uiGo(z.arg);
      break;
    case A_MISSED:  // seen
      uiGo(f.missed[0] == 'T' ? SC_TIMER : SC_ALARMS);
      f.missed[0] = 0;
      break;
    case A_INFO: gUi.mode = MD_INFO; break;
    case A_CAL: gUi.mode = MD_CAL; gUi.month = gUi.day = 0; break;
    case A_CAL_STEP: if (abs(gUi.month + z.arg) <= 1200) gUi.month += z.arg; gUi.day = 0; break;
    case A_CAL_NOW: gUi.month = gUi.day = 0; break;
    case A_CAL_DAY: {
      int day = dayAt(f, x, y);
      if (!day || day == gUi.day) gUi.mode = MD_SCREENS;
      gUi.day = day;
      break;
    }
    case A_NOTE: {
      if (z.arg >= f.nNotes) break;
      const Note& n = f.notes[z.arg];
      if (n.kind == NT_RAIN) uiGo(SC_WEATHER);
      else if (n.kind == NT_PRICE) {
        uiGo(SC_MARKETS);
        gUi.sel = n.arg;
        gUi.mode = MD_QUOTE;
        f.hits[n.arg].kind = PH_NONE;  // seen
      } else {
        int d = f.tm.tm_mday + n.arg;
        Month m = monthAt(f.tm.tm_year + 1900, f.tm.tm_mon);
        for (gUi.month = 0; d > m.days; m = monthAt(m.year, m.month + 1)) { d -= m.days; gUi.month++; }
        gUi.day = d;
        gUi.mode = MD_CAL;
      }
      break;
    }
    case A_BACK: gUi.mode = MD_SCREENS; break;
    case A_QUOTE: gUi.sel = z.arg; gUi.mode = MD_QUOTE; break;
    case A_MPAGE: gUi.page++; break;
    case A_T_PRESET: t.setS = s.presets[z.arg] * 60; break;
    case A_T_ADD: t.add(f.ms, z.arg * 60); break;
    case A_T_MANUAL:
      gUi.manual = !gUi.manual;
      break;
    case A_T_HOUR: t.step(f.ms, z.arg, 0, 0); break;
    case A_T_MIN: t.step(f.ms, 0, z.arg, 0); break;
    case A_T_SEC: t.step(f.ms, 0, 0, z.arg); break;
    case A_T_GO:
      if (t.state == TM_IDLE && t.setS) gUi.manual = false;
      if (t.state == TM_RUN) t.pause(f.ms);
      else t.start(f.ms);
      break;
    case A_T_CANCEL: t.cancel(); break;
    case A_SW_GO: f.watch->toggle(f.ms); break;
    case A_SW_LAP: f.watch->addLap(f.ms); gUi.laps = 0; break;
    case A_SW_RESET: f.watch->reset(); gUi.laps = 0; break;
    case A_SW_PAGE: gUi.laps = (gUi.laps + 1) % ((f.watch->laps + 2) / 3); break;
    case A_AL_NEW:
      for (int i = 0; i < MAX_ALARMS; i++)
        if (!s.alarms[i].used) {
          gUi.sel = i;
          memset(&d, 0, sizeof(d));
          d.hour = 7;
          d.on = d.used = true;
          gUi.mode = MD_EDIT;
          break;
        }
      break;
    case A_AL_EDIT: gUi.sel = z.arg; d = s.alarms[gUi.sel]; gUi.mode = MD_EDIT; break;
    case A_AL_TOGGLE: s.alarms[z.arg].on = !s.alarms[z.arg].on; uiEvent(EV_SAVE); break;
    case A_E_HOUR: d.hour = (d.hour + 24 + z.arg) % 24; break;
    case A_E_MIN: d.minute = (d.minute + 60 + z.arg) % 60; break;
    case A_E_DAY: d.days ^= 1 << z.arg; break;
    case A_E_SAVE: d.on = d.used = true; s.alarms[gUi.sel] = d; uiGo(SC_ALARMS); uiEvent(EV_SAVE); break;
    case A_E_DELETE: memset(&s.alarms[gUi.sel], 0, sizeof(Alarm)); uiGo(SC_ALARMS); uiEvent(EV_SAVE); break;
    case A_STOP: uiEvent(EV_STOP); break;
    case A_SNOOZE: uiEvent(EV_SNOOZE); break;
    case A_AGAIN: uiEvent(EV_TIMER_AGAIN); break;
    case A_BRIGHT: {
      int v = s.brightness + z.arg * 17;
      s.brightness = v < 17 ? 17 : v > 255 ? 255 : v;
      uiEvent(EV_BRIGHTNESS);
      break;
    }
    case A_WIFI: uiEvent(EV_WIFI); break;
    case A_CALIB: uiEvent(EV_CALIBRATE); break;
  }
}

bool uiTapAt(Frame& f, int x, int y, bool held) {
  for (int i = gZoneCount - 1; i >= 0; i--) {  // the last one drawn is on top
    const Zone z = gZones[i];
    if (x < z.x || x >= z.x + z.w || y < z.y || y >= z.y + z.h) continue;
    if (held && !z.rep) return false;
    act(f, z, x, y);
    return true;
  }
  return false;
}
