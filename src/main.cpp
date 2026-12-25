// Almanac - clock, weather, sun and moon, timer, alarms and markets for the
// ESP32 "Cheap Yellow Display".
//
// The main loop runs the touch screen, alarms, drawing and the settings page.
// A task on the other core fetches the weather and prices (net.cpp).
#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <esp_sntp.h>
#include "app.h"
#include "light.h"
#include "net.h"
#include "panel.h"
#include "rollback.h"
#include "sound.h"
#include "touch.h"
#include "ui.h"
#include "web.h"

Feeds gFeeds;
SemaphoreHandle_t gLock;
volatile uint8_t gPending = DO_NOTHING;
volatile uint32_t gClockSetMs = 0;

static bool bootButton() { return digitalRead(PIN_BOOT_BTN) == LOW; }

// Opens the set-up network. Comes back once a Wi-Fi is chosen; if canCancel,
// also after 5 minutes or when the screen or BOOT is pressed.
static void wifiPortal(bool canCancel) {
  char ap[24];
  snprintf(ap, sizeof(ap), FW_NAME "-%04X", (uint16_t)(ESP.getEfuseMac() >> 32));
  uiMessage("Wi-Fi setup", "On your phone, join this Wi-Fi network:", ap, "Then pick your Wi-Fi. If no page opens, go to",
            "http://192.168.4.1", canCancel ? "Tap here to go back" : nullptr);
  WiFiManager wm;
  wm.setDebugOutput(false);  // it would print the password
  wm.setTitle(FW_NAME);
  wm.setHostname(gCfg.hostname);
  wm.setConfigPortalBlocking(false);
  wm.startConfigPortal(ap);
  int x, y;
  while (touchRead(x, y) || bootButton()) delay(20);  // still down from the tap that opened this
  for (uint32_t t0 = millis(); !WiFi.isConnected();) {
    if (wm.process()) break;
    if (canCancel && (touchRead(x, y) || bootButton() || millis() - t0 > 300000)) break;
    delay(5);
  }
}

static void onlineCheck() {
  static bool up = false;
  static uint32_t lost = 0;
  bool now = WiFi.isConnected();
  if (now) lost = millis();
  else if (millis() - lost > 60000) {  // the library gives up after some errors
    lost = millis();
    WiFi.reconnect();
  }
  if (now == up) return;
  up = now;
  uiRedraw();
  if (!now) return;
  MDNS.end();
  if (MDNS.begin(gCfg.hostname)) MDNS.addService("http", "tcp", 80);
  Serial.printf("[wifi] http://%s  http://%s.local\n", WiFi.localIP().toString().c_str(), gCfg.hostname);
}

static void doPending() {
  uint8_t p = gPending;
  gPending = DO_NOTHING;
  if (p == DO_NOTHING) return;
  if (p == DO_CALIBRATE) {
    if (!uiRinging()) uiCalibrate(webLoop);
    return;
  }
  uiSaveNow();
  rollbackAccept();  // a restart somebody asked for is not a failed start
  if (p == DO_WIFI_SETUP) {
    netPause(true);
    webEnd();
    wifiPortal(true);
  } else if (p == DO_WIFI_FORGET) {
    uiMessage("Wi-Fi", nullptr, "Forgetting the network");
    delay(800);
    WiFiManager().resetSettings();
  }
  uiMessage(FW_NAME, nullptr, "Restarting");
  delay(800);  // let the answer to the web page go out
  ESP.restart();
}

void setup() {
  Serial.begin(115200);
  Serial.printf("\n" FW_NAME " " FW_VERSION "\n");
  rollbackBegin();
  gLock = xSemaphoreCreateMutex();
  for (int p : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) {
    pinMode(p, OUTPUT);
    digitalWrite(p, HIGH);  // off
  }
  pinMode(PIN_BOOT_BTN, INPUT_PULLUP);

  storeLoad();
  panelBegin();
  touchBegin();
  soundBegin();
  lightBegin();
  uiBegin();
  uiMessage(FW_NAME, nullptr, "Starting");

  WiFi.setHostname(gCfg.hostname);  // before mode(), or it isn't used
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  if (WiFiManager().getWiFiIsSaved()) WiFi.begin();  // connects by itself; the screens don't wait for it
  else wifiPortal(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // quicker answers from the settings page

  // every hour; by itself the library asks only every 3 hours
  sntp_set_sync_interval(3600000);
  sntp_set_time_sync_notification_cb([](struct timeval*) { gClockSetMs = millis() | 1; });
  configTzTime(gCfg.tz, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  webBegin();
  netBegin();
  rollbackReady();
}

void loop() {
  webLoop();
  int x = 0, y = 0;
  bool down = touchRead(x, y);
  uiTouch(down, x, y);
  static bool btn = false;
  static uint32_t btnMs = 0;
  bool b = bootButton();
  if (b != btn && millis() - btnMs > 50) {
    btn = b;
    btnMs = millis();
    if (b) uiButton();
  }
  onlineCheck();
  doPending();
  lightLoop();
  uiLoop();
  delay(2);
}
