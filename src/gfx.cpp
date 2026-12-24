#include "gfx.h"
#include <math.h>
#include <string.h>

static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

Col mix(Col a, Col b, int t) {
  if (t <= 0) return a;
  if (t >= 255) return b;
  int r = (a >> 11) + (((b >> 11) - (a >> 11)) * t + 127) / 255;
  int g = ((a >> 5) & 63) + ((((b >> 5) & 63) - ((a >> 5) & 63)) * t + 127) / 255;
  int bl = (a & 31) + (((b & 31) - (a & 31)) * t + 127) / 255;
  return (Col)(r << 11 | g << 5 | bl);
}

void Canvas::blend(int x, int y, Col c, int a) {
  if (x < 0 || x >= SCR_W || y < y0 || y >= y1 || a <= 0) return;
  uint16_t& p = px[(y - y0) * SCR_W + x];
  p = mix(p, c, a);
}

void Canvas::rect(int x, int y, int w, int h, Col c) {
  int xa = imax(x, 0), xb = imin(x + w, SCR_W), ya = imax(y, y0), yb = imin(y + h, y1);
  for (int j = ya; j < yb; j++) {
    uint16_t* p = px + (j - y0) * SCR_W;
    for (int i = xa; i < xb; i++) p[i] = c;
  }
}

void Canvas::roundRect(int x, int y, int w, int h, int r, Col c) {
  if (!sees(y, y + h)) return;
  rect(x, y + r, w, h - 2 * r, c);
  for (int k = 0; k < r; k++) {
    int ya = y + k, yb = y + h - 1 - k;
    if (!sees(ya, ya) && !sees(yb, yb)) continue;
    float dy = r - k - 0.5f, in = sqrtf(r * r - dy * dy);
    int solid = (int)floorf(in);
    int a = (int)((in - solid) * 255);
    for (int s = 0; s < 2; s++) {
      int yy = s ? yb : ya;
      rect(x + r - solid, yy, w - 2 * (r - solid), 1, c);
      blend(x + r - solid - 1, yy, c, a);
      blend(x + w - r + solid, yy, c, a);
    }
  }
}

void Canvas::disc(float cx, float cy, float r, Col c) {
  int ya = imax((int)floorf(cy - r - 1), y0), yb = imin((int)ceilf(cy + r + 1), y1 - 1);
  for (int y = ya; y <= yb; y++) {
    float dy = y - cy, o = (r + 0.5f) * (r + 0.5f) - dy * dy;
    if (o <= 0) continue;
    float xo = sqrtf(o), i = (r - 0.5f) * (r - 0.5f) - dy * dy, xi = i > 0 && r > 0.5f ? sqrtf(i) : -1;
    int a = (int)ceilf(cx - xo), b = (int)floorf(cx + xo);
    int sa = b + 1, sb = b;  // solid part
    if (xi >= 0) { sa = (int)ceilf(cx - xi); sb = (int)floorf(cx + xi); }
    if (sb >= sa) rect(sa, y, sb - sa + 1, 1, c);
    for (int x = a; x <= b; x++) {
      if (x == sa && sb >= sa) { x = sb; continue; }
      float dx = x - cx;
      blend(x, y, c, (int)(clamp01(r + 0.5f - sqrtf(dx * dx + dy * dy)) * 255));
    }
  }
}

void Canvas::arc(float cx, float cy, float r, float th, float from, float to, Col c) {
  const float RAD = (float)M_PI / 180, half = th / 2, out = r + half + 0.5f, inn = r - half - 0.5f;
  float sweep = to - from;
  if (sweep <= 0) return;
  bool full = sweep >= 359.9f;
  // unit vectors at both ends; angles run clockwise from the top
  float ax = sinf(from * RAD), ay = -cosf(from * RAD), bx = sinf(to * RAD), by = -cosf(to * RAD);
  float ex = cx + ax * r, ey = cy + ay * r, fx = cx + bx * r, fy = cy + by * r;
  int ya = imax((int)floorf(cy - out), y0), yb = imin((int)ceilf(cy + out), y1 - 1);
  for (int y = ya; y <= yb; y++) {
    float dy = y - cy, o = out * out - dy * dy;
    if (o <= 0) continue;
    int xo = (int)sqrtf(o);
    float i = inn * inn - dy * dy;
    int xi = inn > 0 && i > 0 ? (int)sqrtf(i) : -1;  // the hole
    for (int x = (int)cx - xo - 1; x <= (int)cx + xo + 1; x++) {
      if (xi >= 0 && x == (int)cx - xi + 1) { x = (int)cx + xi; if (xi > 0) continue; }
      float dx = x - cx, d = sqrtf(dx * dx + dy * dy);
      float cov = clamp01(half + 0.5f - fabsf(d - r));
      if (cov <= 0) continue;
      if (!full) {
        bool afterA = ax * dy - ay * dx >= 0, beforeB = dx * by - dy * bx >= 0;
        bool inside = sweep <= 180 ? afterA && beforeB : afterA || beforeB;
        if (!inside) {
          float d1 = sqrtf((x - ex) * (x - ex) + (y - ey) * (y - ey));
          float d2 = sqrtf((x - fx) * (x - fx) + (y - fy) * (y - fy));
          cov = clamp01(half + 0.5f - (d1 < d2 ? d1 : d2));
        }
      }
      blend(x, y, c, (int)(cov * 255));
    }
  }
}

void Canvas::ring(float cx, float cy, float r, float th, Col c) { arc(cx, cy, r, th, 0, 360, c); }

void Canvas::line(float xa, float ya, float xb, float yb, float w, Col c) {
  if (ya > yb) { float t = ya; ya = yb; yb = t; t = xa; xa = xb; xb = t; }
  const float half = w / 2, pad = half + 1;
  int ra = imax((int)floorf(ya - pad), y0), rb = imin((int)ceilf(yb + pad), y1 - 1);
  float vx = xb - xa, vy = yb - ya, len2 = vx * vx + vy * vy;
  for (int y = ra; y <= rb; y++) {
    // the stretch of the segment that can reach this row
    float t0 = 0, t1 = 1;
    if (vy > 0.001f) {
      t0 = clamp01((y - pad - ya) / vy);
      t1 = clamp01((y + pad - ya) / vy);
    }
    float x0 = xa + vx * t0, x1 = xa + vx * t1;
    if (x0 > x1) { float t = x0; x0 = x1; x1 = t; }
    for (int x = imax((int)floorf(x0 - pad), 0); x <= imin((int)ceilf(x1 + pad), SCR_W - 1); x++) {
      float px_ = x - xa, py = y - ya;
      float t = len2 > 0 ? clamp01((px_ * vx + py * vy) / len2) : 0;
      float dx = px_ - vx * t, dy = py - vy * t;
      blend(x, y, c, (int)(clamp01(half + 0.5f - sqrtf(dx * dx + dy * dy)) * 255));
    }
  }
}

void Canvas::tri(float xa, float ya, float xb, float yb, float xc, float yc, Col c) {
  if ((xb - xa) * (yc - ya) - (yb - ya) * (xc - xa) < 0) {
    float t = xb; xb = xc; xc = t;
    t = yb; yb = yc; yc = t;
  }
  const float X[4] = {xa, xb, xc, xa}, Y[4] = {ya, yb, yc, ya};
  float nx[3], ny[3];
  for (int i = 0; i < 3; i++) {
    float ex = X[i + 1] - X[i], ey = Y[i + 1] - Y[i], l = sqrtf(ex * ex + ey * ey);
    if (l < 0.001f) return;
    nx[i] = -ey / l;
    ny[i] = ex / l;
  }
  int top = (int)floorf(fminf(ya, fminf(yb, yc))) - 1, bot = (int)ceilf(fmaxf(ya, fmaxf(yb, yc))) + 1;
  int l = (int)floorf(fminf(xa, fminf(xb, xc))) - 1, r = (int)ceilf(fmaxf(xa, fmaxf(xb, xc))) + 1;
  for (int y = imax(top, y0); y <= imin(bot, y1 - 1); y++)
    for (int x = l; x <= r; x++) {
      float d = 1e9f;
      for (int i = 0; i < 3; i++) d = fminf(d, (x - X[i]) * nx[i] + (y - Y[i]) * ny[i]);
      blend(x, y, c, (int)(clamp01(d + 0.5f) * 255));
    }
}

void Canvas::vfade(int x, int y, int h, Col c, int a) {
  for (int j = imax(y, y0); j < imin(y + h, y1); j++) blend(x, j, c, a * (y + h - j) / h);
}

// ---- text ----

static uint32_t nextChar(const char*& s) {
  uint8_t c = *s++;
  if (c < 0x80) return c;
  int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
  uint32_t v = c & (0x3F >> n);
  while (n-- && (*s & 0xC0) == 0x80) v = v << 6 | (*s++ & 0x3F);
  return v;
}

static const Glyph* find(const Font& f, uint32_t cp) {
  int a = 0, b = f.count - 1;
  // the digit fonts list their characters in no particular order
  if (f.count < 32) {
    for (int i = 0; i < f.count; i++)
      if (f.codes[i] == cp) return &f.glyphs[i];
    return nullptr;
  }
  while (a <= b) {
    int m = (a + b) / 2;
    if (f.codes[m] == cp) return &f.glyphs[m];
    if (f.codes[m] < cp) a = m + 1;
    else b = m - 1;
  }
  return cp == '?' ? nullptr : find(f, '?');
}

int textWidth(const Font& f, const char* s) {
  int w = 0;
  while (*s) {
    const Glyph* g = find(f, nextChar(s));
    if (g) w += g->adv;
  }
  return w;
}

int Canvas::text(const Font& f, const char* s, int x, int y, Col c, Align al) {
  int w = al == LEFT && !sees(y - f.cap, y + 2 * f.cap) ? 0 : textWidth(f, s);
  if (al == CENTER) x -= w / 2;
  else if (al == RIGHT) x -= w;
  if (!sees(y - f.cap, y + 2 * f.cap)) return w;
  const int base = y + f.cap;
  while (*s) {
    const Glyph* g = find(f, nextChar(s));
    if (!g) continue;
    int gy = base + g->y;
    for (int j = imax(0, y0 - gy); j < g->h && gy + j < y1; j++) {
      int i0 = j * g->w;
      for (int i = 0; i < g->w; i++) {
        int k = i0 + i, v = (f.bits[g->off + (k >> 1)] >> ((k & 1) * 4)) & 15;
        if (v) blend(x + g->x + i, gy + j, c, v * 17);
      }
    }
    x += g->adv;
  }
  return w;
}

int Canvas::textFit(const Font& f, const char* s, int x, int y, int maxW, Col c, Align al) {
  if (!sees(y - f.cap, y + 2 * f.cap)) return 0;
  if (textWidth(f, s) <= maxW) return text(f, s, x, y, c, al);
  char b[64];
  strncpy(b, s, sizeof(b) - 4);
  b[sizeof(b) - 4] = 0;
  int n = (int)strlen(b);
  while (n > 0) {
    // drop one whole character, then try with an ellipsis
    do n--; while (n > 0 && (b[n] & 0xC0) == 0x80);
    while (n > 0 && b[n - 1] == ' ') n--;
    strcpy(b + n, "\xE2\x80\xA6");
    if (textWidth(f, b) <= maxW) break;
  }
  return text(f, b, x, y, c, al);
}
