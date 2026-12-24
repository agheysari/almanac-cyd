#include "touch.h"
#include "app.h"
#include <SPI.h>
#include <XPT2046_Touchscreen.h>

static const int IRQ = 36, MOSI_ = 32, MISO_ = 39, CLK = 25, CS = 33;
static SPIClass sSpi(VSPI);
static XPT2046_Touchscreen sTs(CS, IRQ);

void touchBegin() {
  sSpi.begin(CLK, MISO_, MOSI_, CS);
  sTs.begin(sSpi);
  sTs.setRotation(1);  // landscape; a turned screen is handled in touchRead()
}

bool touchRaw(int& rx, int& ry) {
  if (!sTs.touched()) return false;
  TS_Point p = sTs.getPoint();
  if (p.z < 300) return false;
  rx = p.x;
  ry = p.y;
  return true;
}

bool touchRead(int& x, int& y) {
  int rx, ry;
  const Settings& c = gCfg;
  if (c.calX1 == c.calX0 || c.calY1 == c.calY0 || !touchRaw(rx, ry)) return false;
  x = constrain((long)(rx - c.calX0) * 320 / (c.calX1 - c.calX0), 0L, 319L);
  y = constrain((long)(ry - c.calY0) * 240 / (c.calY1 - c.calY0), 0L, 239L);
  if (c.flip) {
    x = 319 - x;
    y = 239 - y;
  }
  return true;
}
