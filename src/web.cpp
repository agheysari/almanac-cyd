#include "web.h"
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include "app.h"
#include "feeds.h"
#include "light.h"
#include "net.h"
#include "panel.h"
#include "rollback.h"
#include "sound.h"
#include "ui.h"
#include "web_page.h"

static WebServer server(80);
static bool sUpdateOk = false;

// Optional password: user "admin".
static bool authed() {
  if (!gCfg.webPass[0] || server.authenticate("admin", gCfg.webPass)) return true;
  server.requestAuthentication(BASIC_AUTH, FW_NAME);
  return false;
}

static void sendJson(const JsonDocument& doc, int code = 200) {
  String out;
  serializeJson(doc, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", out);
}
static void sendOk(bool ok = true, int code = 200) { server.send(code, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}"); }

static void getConfig() {
  if (!authed()) return;
  JsonDocument doc;
  configToJson(gCfg, doc.to<JsonObject>(), false);
  sendJson(doc);
}

static void postConfig() {
  if (!authed()) return;
  JsonDocument in;
  if (deserializeJson(in, server.arg("plain")) || !in.is<JsonObject>()) return sendOk(false, 400);
  lockData();
  Ticker was[MAX_TICKERS];
  memcpy(was, gCfg.tickers, sizeof(was));
  uint32_t c = configFromJson(gCfg, in.as<JsonObjectConst>());
  if (c & CHG_PLACE) {  // the old forecast is for somewhere else
    gFeeds.wx.ts = 0;
    gFeeds.wxFailed = false;
  }
  if (c & CHG_TICKERS) {
    quotesMove(was, gCfg.tickers, gFeeds.q);
    uiTickersMoved(was);
    gFeeds.quoteFailed = false;
  }
  unlockData();
  bool ok = !c || storeSave();
  if (c & CHG_TZ) {
    setenv("TZ", gCfg.tz, 1);
    tzset();
  }
  if (c & CHG_DISPLAY) panelApply();
  netRefresh(c & (CHG_PLACE | CHG_MODULES), c & (CHG_TICKERS | CHG_MODULES));
  uiRedraw();
  JsonDocument out;
  out["ok"] = ok;
  out["reboot"] = (c & CHG_REBOOT) != 0;
  sendJson(out);
}

static void timeText(JsonDocument& d, const char* key, time_t t) {
  char b[32];
  struct tm x;
  localtime_r(&t, &x);
  strftime(b, sizeof(b), "%Y-%m-%d %H:%M:%S", &x);
  d[key] = b;
}

// Why the board last started
static const char* resetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power";
    case ESP_RST_SW: return "restart";
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "low voltage";
    default: return "other";
  }
}

static void getStatus() {
  if (!authed()) return;
  JsonDocument d;
  d["fw"] = FW_VERSION;
  d["update"] = rollbackState();
  d["ip"] = WiFi.localIP().toString();
  d["ssid"] = WiFi.SSID();
  d["rssi"] = WiFi.RSSI();
  d["uptime"] = millis() / 1000;
  d["heap"] = ESP.getFreeHeap();
  d["minHeap"] = ESP.getMinFreeHeap();
  d["panel"] = panelName();
  d["frameMs"] = panelFrameUs() / 1000;
  d["screen"] = uiScreenName();
  d["light"] = lightMv();
  d["room"] = uiRoomLight();
  JsonArray nt = d["notes"].to<JsonArray>();
  for (int i = 0; const char* n = uiNote(i); i++) nt.add(n);
  d["reset"] = resetReason();
  char id[5];
  snprintf(id, sizeof(id), "%04X", (uint16_t)(ESP.getEfuseMac() >> 32));  // as in the name of its set-up network
  d["board"] = id;
  d["touches"] = gTouchCount;
  JsonArray tl = d["lastTouches"].to<JsonArray>();  // newest first: [seconds ago, x, y, held ms]
  for (uint32_t i = 0; i < 6 && i < gTouchCount; i++) {
    const TouchLog& t = gTouches[(gTouchCount - 1 - i) % 6];
    JsonArray a = tl.add<JsonArray>();
    a.add((millis() - t.ms) / 1000);
    a.add(t.x);
    a.add(t.y);
    a.add(t.held);
  }
  d["ringing"] = uiRinging();
  if (uiTimerLeft() >= 0) d["timer"] = uiTimerLeft();
  if (uiStopwatch() >= 0) d["stopwatch"] = uiStopwatch();
  time_t now = time(nullptr);
  d["clock"] = now > CLOCK_VALID;
  if (now > CLOCK_VALID) timeText(d, "time", now);
  if (gClockSetMs) d["clockSet"] = (millis() - gClockSetMs) / 1000;  // seconds since the network last set it
  if (uiNextAlarm()) timeText(d, "nextAlarm", uiNextAlarm());
  lockData();
  JsonObject w = d["weather"].to<JsonObject>();
  const bool wx = gCfg.has(SC_WEATHER), mk = gCfg.has(SC_MARKETS);
  w["status"] = wx ? gFeeds.wxStatus : "off";
  if (wx && gFeeds.wx.ts) {
    w["temp"] = gFeeds.wx.temp;
    w["cond"] = condName(gFeeds.wx.cond);
    w["age"] = (millis() - gFeeds.wx.ts) / 1000;
  }
  d["quoteStatus"] = mk ? gFeeds.quoteStatus : "off";
  JsonArray q = d["quotes"].to<JsonArray>();
  for (int i = 0; mk && i < MAX_TICKERS; i++) {
    if (!gCfg.tickers[i].symbol[0]) continue;
    JsonObject o = q.add<JsonObject>();
    o["s"] = gCfg.tickers[i].symbol;
    if (!gFeeds.q[i].ts) continue;
    o["price"] = gFeeds.q[i].price;
    o["pct"] = quotePct(gFeeds.q[i]);
    o["cur"] = gFeeds.q[i].currency;
    o["age"] = (millis() - gFeeds.q[i].ts) / 1000;
  }
  unlockData();
  sendJson(d);
}

// What the display shows now, as a 16-bit BMP. Network details are hidden.
static void getScreen() {
  if (!authed()) return;
  static const uint32_t PIXELS = 320 * 240 * 2;
  uint8_t h[66] = {'B', 'M'};
  auto u32 = [&](int at, uint32_t v) { memcpy(h + at, &v, 4); };
  u32(2, sizeof(h) + PIXELS);
  u32(10, sizeof(h));
  u32(14, 40);
  u32(18, 320);
  u32(22, (uint32_t)-240);  // negative: top row first
  h[26] = 1;
  h[28] = 16;
  h[30] = 3;  // the three colour masks follow
  u32(34, PIXELS);
  u32(54, 0xF800);
  u32(58, 0x07E0);
  u32(62, 0x001F);
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(sizeof(h) + PIXELS);
  server.send(200, "image/bmp", "");
  server.sendContent((const char*)h, sizeof(h));
  uiCapture([](const uint8_t* data, size_t len) { server.sendContent((const char*)data, len); });
}

static void postAction() {
  if (!authed()) return;
  String a = server.arg("do");
  if (a == "tap") uiTap(constrain(server.arg("x").toInt(), 0, 319), constrain(server.arg("y").toInt(), 0, 239));
  else if (a == "next") uiButton();
  else if (a == "refresh") netRefresh(true, true);
  else if (a == "testsound") { if (!uiRinging()) soundPlay(TUNE_TEST); }
  else if (a == "testbeep") { if (!uiRinging()) soundPlay(TUNE_HOUR); }
  else if (a == "calibrate") gPending = DO_CALIBRATE;
  else if (a == "reboot") gPending = DO_REBOOT;
  else if (a == "wifireset") gPending = DO_WIFI_FORGET;
  else if (a == "factory") {
    storeFactory();
    gPending = DO_REBOOT;
  } else return sendOk(false, 400);
  sendOk();
}

static void onUpload() {
  if (gCfg.webPass[0] && !server.authenticate("admin", gCfg.webPass)) return;  // onUploadDone answers
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    sUpdateOk = false;
    if (rollbackOnTrial()) return;  // the upload would overwrite the version to go back to
    netPause(true);                 // HTTPS during an upload runs out of memory
    sUpdateOk = Update.begin(UPDATE_SIZE_UNKNOWN);
    if (sUpdateOk) uiMessage("Updating", nullptr, "Receiving new firmware", "Keep the device powered.");
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (sUpdateOk && Update.write(up.buf, up.currentSize) != up.currentSize) sUpdateOk = false;
  } else if (up.status == UPLOAD_FILE_END) {
    if (sUpdateOk) sUpdateOk = Update.end(true);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    sUpdateOk = false;
    netPause(false);
  }
}

static void onUploadDone() {
  if (!authed()) return;
  if (sUpdateOk) {
    sendOk();
    gPending = DO_REBOOT;
    return;
  }
  netPause(false);
  uiRedraw();
  JsonDocument d;
  d["ok"] = false;
  d["error"] = rollbackOnTrial() ? "Still checking the last update - try again in a minute" : Update.errorString();
  sendJson(d, rollbackOnTrial() ? 409 : 500);
}

void webBegin() {
  server.on("/", HTTP_GET, []() {
    if (!authed()) return;
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html", INDEX_HTML);
  });
  server.on("/api/config", HTTP_GET, getConfig);
  server.on("/api/config", HTTP_POST, postConfig);
  server.on("/api/status", HTTP_GET, getStatus);
  server.on("/api/screen", HTTP_GET, getScreen);
  server.on("/api/action", HTTP_POST, postAction);
  server.on("/update", HTTP_POST, onUploadDone, onUpload);
  server.onNotFound([]() {
    server.sendHeader("Location", "/");
    server.send(302, "text/plain", "");
  });
  server.begin();
}

void webLoop() { server.handleClient(); }
void webEnd() { server.stop(); }
