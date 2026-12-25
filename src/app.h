// State shared between the main loop, the fetch task and the web server.
#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config.h"
#include "model.h"

// CYD pins
#define PIN_LED_R     4   // RGB LED, active LOW
#define PIN_LED_G     16
#define PIN_LED_B     17
#define PIN_BOOT_BTN  0
#define PIN_BACKLIGHT 21
#define PIN_SPEAKER   26

// Written by the fetch task, guarded by gLock
struct Feeds {
  Weather wx;
  Quote q[MAX_TICKERS];
  char wxStatus[40], quoteStatus[40];  // for the settings page
  bool wxFailed, quoteFailed;          // the last try didn't work
};
extern Feeds gFeeds;
extern SemaphoreHandle_t gLock;
inline void lockData() { xSemaphoreTake(gLock, portMAX_DELAY); }
inline void unlockData() { xSemaphoreGive(gLock); }

// Settings belong to the main loop, which also runs the web server. It takes
// gLock to change them, because the fetch task copies what it needs.
extern Settings gCfg;
void storeLoad();
bool storeSave();
void storeFactory();  // everything back to its default, except what belongs to this board

// Things asked for by the web page or a tap, done by the main loop
enum Pending : uint8_t { DO_NOTHING = 0, DO_REBOOT, DO_WIFI_FORGET, DO_WIFI_SETUP, DO_CALIBRATE };
extern volatile uint8_t gPending;
extern volatile uint32_t gClockSetMs;  // millis() when a time server last set the clock, 0 = never
