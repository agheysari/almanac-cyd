// Runs the screens on the device: alarms, timer, idle behaviour, light and drawing.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <time.h>

void uiBegin();
void uiLoop();
void uiTouch(bool down, int x, int y);  // call on every loop
void uiButton();                        // BOOT button
void uiTap(int x, int y);               // a tap from the settings page
void uiRedraw();
void uiTickersMoved(const struct Ticker* was);  // an open chart and the alerts stay with their symbols
void uiSaveNow();                       // changes made on the screen are saved a moment later; this does it now
void uiShow(uint8_t screen);
void uiCapture(void (*out)(const uint8_t* data, size_t len));
const char* uiScreenName();
time_t uiNextAlarm();                   // 0 = none
bool uiRinging();
const char* uiNote(int i);              // what Home has to say, nullptr = no more
int uiRoomLight();                      // 0 = dark .. 100 = lit
int uiTimerLeft();                      // seconds, -1 = no timer
int uiStopwatch();                      // seconds, -1 = not running
struct TouchLog { uint32_t ms; uint16_t held; int16_t x, y; };  // presses on the screen itself
extern TouchLog gTouches[6];            // the latest ones
extern uint32_t gTouchCount;
void uiMessage(const char* title, const char* l1 = nullptr, const char* l2 = nullptr, const char* l3 = nullptr,
               const char* l4 = nullptr, const char* l5 = nullptr);
bool uiCalibrate(void (*idle)());
