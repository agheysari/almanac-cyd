// A full 16-bit frame needs 150 KB, too much next to Wi-Fi and TLS. So the
// screen is drawn in eight strips through two small buffers: while DMA sends
// one, the next is drawn into the other.
#include "panel.h"
#include "app.h"
#include <TFT_eSPI.h>
#include <esp_heap_caps.h>

static const int STRIP_H = 30;
static TFT_eSPI tft;
static uint16_t* sBuf[2] = {nullptr, nullptr};
static bool sDma = false, sSt7789 = false;
static uint32_t sFrameUs = 0;

#ifdef ILI9341_2_DRIVER
// Many boards sold as ILI9341 have an ST7789. It understands the drawing
// commands, but takes the ILI9341's voltage and gamma settings for something else.
static bool isSt7789() {
  SPIClass& spi = tft.getSPIinstance();
  uint32_t v = 0;
  spi.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
  digitalWrite(TFT_CS, LOW);
  digitalWrite(TFT_DC, LOW);
  spi.transfer(0x04);  // read display ID
  digitalWrite(TFT_DC, HIGH);
  for (int i = 0; i < 4; i++) v = v << 8 | spi.transfer(0);
  digitalWrite(TFT_CS, HIGH);
  spi.endTransaction();
  for (int shift = 0; shift < 3; shift++) {  // the answer starts a bit or two late
    uint16_t id = (v << shift) >> 8;
    if (id == 0x81B3 || id == 0x8552) return true;
  }
  return false;
}

// Back to the chip's own voltages and gamma, then made to act like an ILI9341
// for direction and colour order, which TFT_eSPI sets afterwards.
static void setupSt7789() {
  tft.writecommand(0x01);  // software reset
  delay(150);
  tft.writecommand(0x11);  // wake up
  delay(120);
  tft.writecommand(0x3A);  // 16-bit pixels
  tft.writedata(0x55);
  tft.writecommand(0xC0);  // LCMCTRL: no built-in mirroring, colour swap or inversion
  tft.writedata(0x00);
  tft.writecommand(0x29);  // display on
}
const char* panelName() { return sSt7789 ? "ST7789" : "ILI9341"; }
#else
const char* panelName() { return "ST7789"; }
#endif

void panelBegin() {
  ledcSetup(7, 5000, 8);
  ledcAttachPin(PIN_BACKLIGHT, 7);
  ledcWrite(7, 0);  // dark until there is a picture
  tft.init();
#ifdef ILI9341_2_DRIVER
  for (int i = 0; i < 3 && !sSt7789; i++) sSt7789 = isSt7789();
  if (sSt7789) setupSt7789();
#endif
  panelApply();
  tft.fillScreen(TFT_BLACK);
  // before Wi-Fi and TLS break up the memory
  for (auto& b : sBuf) b = (uint16_t*)heap_caps_malloc(SCR_W * STRIP_H * 2, MALLOC_CAP_DMA);
  sDma = sBuf[0] && sBuf[1] && tft.initDMA();
  tft.setSwapBytes(false);
  if (!sDma) Serial.println("[panel] no DMA, drawing slower");
}

void panelApply() {
  tft.setRotation(gCfg.flip ? 3 : 1);
  tft.invertDisplay(gCfg.invert);
}

void panelBacklight(uint8_t v) {
  static int last = -1;
  if (v == last) return;
  last = v;
  ledcWrite(7, v);
}

// k: above 0 makes colours richer, below 0 paler. warm: above 0 takes out blue, below 0 red.
static uint16_t correct(uint16_t v, int k, int warm) {
  int c[3] = {(v >> 11) * 255 / 31, ((v >> 5) & 63) * 255 / 63, (v & 31) * 255 / 31};
  int lo = min(c[0], min(c[1], c[2])), hi = max(c[0], max(c[1], c[2]));
  for (int& x : c) x -= x * (255 - x) / 255 * k / 300;
  if (hi - lo > 12) {  // less than this is a grey, give or take rounding
    int lum = (c[0] * 77 + c[1] * 150 + c[2] * 29) >> 8;
    lo = min(c[0], min(c[1], c[2]));
    int gain = min(k * 256 / 120, lo * 256 / max(lum - lo, 1));  // stops at fully saturated, so the hue stays
    for (int& x : c) x = constrain(x + (x - lum) * gain / 256, 0, 255);
  }
  c[1] -= c[1] * abs(warm) / 1000;
  if (warm > 0) c[2] -= c[2] * warm / 200;
  else c[0] += c[0] * warm / 200;
  return ((c[0] * 31 + 127) / 255) << 11 | ((c[1] * 63 + 127) / 255) << 5 | ((c[2] * 31 + 127) / 255);
}

// Colour adjustment and byte order, on a finished strip. A screen has few
// different colours, so the answers are kept.
static void finish(uint16_t* p, int n) {
  // 50 on both sliders is the standard: a mild correction on an ST7789, which
  // looks a little pale and bluish, none on others
  const int k = gCfg.colorStrength - 50 + (sSt7789 ? 25 : 0), warm = (gCfg.warmth - 50) * 8 / 5 + (sSt7789 ? 20 : 0);
  static struct { uint16_t in, out; } cache[512];  // all zeros is right: black stays black
  static int ck = 0, cw = 0;
  if (k != ck || warm != cw) {
    memset(cache, 0, sizeof(cache));
    ck = k;
    cw = warm;
  }
  uint16_t last = 0, out = 0;
  for (uint16_t* e = p + n; p < e; p++) {
    if (*p != last) {
      last = *p;
      auto& s = cache[(last ^ last >> 7) & 511];
      if (s.in != last) {
        s.in = last;
        s.out = __builtin_bswap16(k || warm ? correct(last, k, warm) : last);
      }
      out = s.out;
    }
    *p = out;
  }
}

void panelDraw(DrawFn fn) {
  if (!sBuf[0]) return;
  uint32_t t0 = micros();
  tft.startWrite();
  for (int y = 0, i = 0; y < SCR_H; y += STRIP_H, i++) {
    uint16_t* b = sBuf[sDma ? i & 1 : 0];
    Canvas c = {b, y, y + STRIP_H};
    fn(c);
    finish(b, SCR_W * STRIP_H);
    // waits for the strip before this one, whose buffer comes next
    if (sDma) tft.pushImageDMA(0, y, SCR_W, STRIP_H, b);
    else tft.pushImage(0, y, SCR_W, STRIP_H, b);
  }
  if (sDma) tft.dmaWait();
  tft.endWrite();
  sFrameUs = micros() - t0;
}

void panelCapture(DrawFn fn, void (*out)(const uint8_t*, size_t)) {
  if (!sBuf[0]) return;
  for (int y = 0; y < SCR_H; y += STRIP_H) {
    Canvas c = {sBuf[0], y, y + STRIP_H};
    fn(c);
    out((const uint8_t*)sBuf[0], SCR_W * STRIP_H * 2);
  }
}

uint32_t panelFrameUs() { return sFrameUs; }
