// XPT2046 resistive touch on the CYD's second SPI bus.
#pragma once

void touchBegin();
bool touchRaw(int& rx, int& ry);  // readings of the chip, false if not pressed
bool touchRead(int& x, int& y);   // screen coordinates, false if not pressed
