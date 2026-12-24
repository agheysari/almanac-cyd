// Drawing for the 320x240 screen, one horizontal strip at a time.
// No hardware in here: tools/sim runs the same code on a PC.
#pragma once
#include <stdint.h>

typedef uint16_t Col;  // RGB565
constexpr Col rgb(uint32_t c) { return (Col)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
Col mix(Col a, Col b, int t);  // a to b, t = 0..255

struct Glyph { uint32_t off; uint8_t w, h; int8_t x, y; uint8_t adv; };
struct Font { const uint8_t* bits; const Glyph* glyphs; const uint16_t* codes; uint16_t count; uint8_t cap; };
extern const Font F13, F16, F22;  // text: ASCII and Latin-1
extern const Font F44, F98;       // digits (F44 also has + - % , . / and the degree sign)

enum Align : uint8_t { LEFT, CENTER, RIGHT };

static const int SCR_W = 320, SCR_H = 240;

// Every call takes screen coordinates and only touches rows y0..y1-1.
struct Canvas {
  uint16_t* px;  // SCR_W * (y1 - y0) pixels
  int y0, y1;

  bool sees(int top, int bottom) const { return bottom >= y0 && top < y1; }
  void blend(int x, int y, Col c, int a);  // a = 0..255
  void rect(int x, int y, int w, int h, Col c);
  void roundRect(int x, int y, int w, int h, int r, Col c);
  void disc(float cx, float cy, float r, Col c);
  void ring(float cx, float cy, float r, float th, Col c);
  // part of a ring with round ends, clockwise from the top, in degrees
  void arc(float cx, float cy, float r, float th, float from, float to, Col c);
  void line(float xa, float ya, float xb, float yb, float w, Col c);
  void tri(float xa, float ya, float xb, float yb, float xc, float yc, Col c);
  void vfade(int x, int y, int h, Col c, int a);  // column fading out downwards

  // y is the top of the capital letters. Returns the width.
  int text(const Font& f, const char* s, int x, int y, Col c, Align al = LEFT);
  int textFit(const Font& f, const char* s, int x, int y, int maxW, Col c, Align al = LEFT);
};

int textWidth(const Font& f, const char* s);
