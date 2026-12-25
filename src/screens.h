// All screens and what a tap on them does. No hardware in here: ui.cpp runs it
// on the device and tools/sim runs it on a PC.
#pragma once
#include "astro.h"
#include "gfx.h"
#include "model.h"

enum Mode : uint8_t { MD_SCREENS = 0, MD_QUOTE, MD_EDIT, MD_INFO, MD_RING, MD_NIGHT, MD_CAL };
enum RingKind : uint8_t { RK_NONE = 0, RK_ALARM, RK_TIMER };

// What the screens need from the rest of the firmware
enum UiEvent : uint8_t { EV_SAVE = 0, EV_STOP, EV_SNOOZE, EV_TIMER_AGAIN, EV_CALIBRATE, EV_WIFI, EV_REFRESH, EV_BRIGHTNESS };
void uiEvent(uint8_t ev);

struct Sky {
  int32_t key;          // minute and place it was worked out for
  SunTimes sun;
  float curve[49];      // sun altitude every half hour from local midnight
  time_t midnight;
  float nowAlt, moon;   // degrees
  time_t full, newMoon;
};

// Something to say on Home, on the line above the cards
enum NoteKind : uint8_t { NT_PRICE = 0, NT_RAIN, NT_DATE };
struct Note {
  uint8_t kind;
  int8_t arg;           // ticker, or days from today
  bool up;              // prices: which way
  char text[48];
};
#define MAX_NOTES 12

// One frame's worth of data, copied so the fetch task can't change it half-way
struct Frame {
  Settings* cfg;
  Timer* timer;
  Stopwatch* watch;
  Weather wx;
  Quote q[MAX_TICKERS];
  Sky sky;
  time_t now;
  struct tm tm;
  uint32_t ms;
  bool clockOk, wifi, wxFailed, quoteFailed;
  int rssi;
  char ip[16], ssid[33];
  time_t nextAlarm, snoozeAt;
  uint8_t ring;
  char ringLabel[17];
  char* missed;         // an alarm nobody stopped, empty = none; a tap clears it
  PriceHit* hits;       // per ticker; a tap clears one
  Note notes[MAX_NOTES];
  uint8_t nNotes;
};

struct Ui {
  uint8_t screen, mode;
  uint8_t page;         // Markets page
  int16_t month;        // calendar: months away from this one
  uint8_t day;          // calendar: the day whose name is shown, 0 = none
  bool manual;          // Timer: arrows for hours, minutes and seconds
  uint8_t laps;         // Stopwatch: page of the list, 0 = the latest
  int8_t sel;           // alarm slot or ticker shown
  Alarm draft;          // alarm being edited
};
extern Ui gUi;

extern const char* const SCREEN_NAMES[SC_COUNT];
#define THEME_COUNT 6
struct Palette { uint32_t bg, card, line, text, dim, acc, cool, up, down, sun, cloud; };
extern const Palette THEMES[THEME_COUNT];

void skyUpdate(Sky& s, const Settings& c, time_t now);  // cheap when nothing changed
void notesUpdate(Frame& f);                             // what there is to say now
void drawFrame(Canvas& c, Frame& f);                    // call once per strip
void drawMessage(Canvas& c, uint8_t theme, const char* title, const char* const* lines, int n, int big);
bool uiTapAt(Frame& f, int x, int y, bool held);        // held: repeat while the finger stays down
void uiGo(uint8_t screen);
void uiNext(const Settings& s, uint16_t mask);  // the next one in the bar that is in the mask

struct Zone { int16_t x, y, w, h; uint8_t act; int8_t arg; bool rep; };
extern Zone gZones[40];
extern int gZoneCount;
