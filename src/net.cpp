// Runs on core 0, so the screen and the alarms never wait for the internet.
// One request at a time: two TLS connections don't fit in memory.
#include "net.h"
#include "app.h"
#include "feeds.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

static volatile bool sPaused = false, sBusy = false, sWxNow = true, sQuotesNow = true;

void netRefresh(bool w, bool q) {
  if (w) sWxNow = true;
  if (q) sQuotesNow = true;
}

void netPause(bool on) {
  sPaused = on;
  for (uint32_t t0 = millis(); on && sBusy && millis() - t0 < 12000;) delay(20);  // let a running request finish
}

// Returns true if the answer was JSON; why gets a short reason otherwise.
static bool getJson(const char* url, void (*makeFilter)(JsonDocument&), JsonDocument& doc, char* why, size_t n) {
  static WiFiClientSecure tls;
  tls.setInsecure();  // public data, nothing secret is sent
  HTTPClient http;
  http.useHTTP10(true);  // no chunked answers, so the JSON can be read straight from the connection
  http.setReuse(false);
  http.setConnectTimeout(8000);
  http.setTimeout(12000);
  http.setUserAgent("Mozilla/5.0");  // Yahoo turns away unknown programs
  bool ok = false;
  if (!http.begin(tls, url)) strlcpy(why, "connection failed", n);
  else {
    int code = http.GET();
    if (code != 200) {
      if (code > 0) snprintf(why, n, "HTTP error %d", code);
      else strlcpy(why, HTTPClient::errorToString(code).c_str(), n);
    } else {
      JsonDocument filter;
      makeFilter(filter);
      DeserializationError e = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter),
                                               DeserializationOption::NestingLimit(14));
      ok = !e;
      if (e) snprintf(why, n, "bad answer (%s)", e.c_str());
    }
    http.end();
  }
  tls.stop();
  return ok;
}

static bool fetchWeather() {
  lockData();
  float lat = gCfg.lat, lon = gCfg.lon;
  unlockData();
  char url[640], why[40] = "OK";
  weatherUrl(url, sizeof(url), lat, lon);
  JsonDocument doc;
  static Weather w;
  bool ok = getJson(url, weatherFilter, doc, why, sizeof(why));
  if (ok && !weatherParse(doc, w)) {
    ok = false;
    strlcpy(why, "no forecast in the answer", sizeof(why));
  }
  w.ts = millis() | 1;
  lockData();
  if (lat == gCfg.lat && lon == gCfg.lon) {  // else it belongs to the old place
    if (ok) gFeeds.wx = w;
    gFeeds.wxFailed = !ok;
    strlcpy(gFeeds.wxStatus, why, sizeof(gFeeds.wxStatus));
  }
  unlockData();
  if (!ok) Serial.printf("[weather] %s\n", why);
  return ok;
}

static bool fetchQuotes(bool& open) {
  static Ticker t[MAX_TICKERS];
  static Quote q[MAX_TICKERS];
  lockData();
  memcpy(t, gCfg.tickers, sizeof(t));
  unlockData();
  open = false;
  if (!t[0].symbol[0]) return true;
  char url[512], why[40] = "OK";
  quotesUrl(url, sizeof(url), t);
  JsonDocument doc;
  memset(q, 0, sizeof(q));
  bool ok = getJson(url, quotesFilter, doc, why, sizeof(why));
  if (ok && !quotesParse(doc, t, q, millis() | 1)) {
    ok = false;
    strlcpy(why, "no prices in the answer", sizeof(why));
  }
  time_t now = time(nullptr);
  lockData();
  if (!memcmp(t, gCfg.tickers, sizeof(t))) {
    for (int i = 0; i < MAX_TICKERS; i++) {
      if (q[i].ts) gFeeds.q[i] = q[i];  // one that is missing this time keeps its old price
      open |= quoteOpen(gFeeds.q[i], now);
    }
    gFeeds.quoteFailed = !ok;
    strlcpy(gFeeds.quoteStatus, why, sizeof(gFeeds.quoteStatus));
  }
  unlockData();
  if (!ok) Serial.printf("[quotes] %s\n", why);
  return ok;
}

static void netTask(void*) {
  uint32_t wxAt = 0, quotesAt = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(200));
    sBusy = true;
    if (sPaused || WiFi.status() != WL_CONNECTED || time(nullptr) < CLOCK_VALID) {
      sBusy = false;
      continue;
    }
    if (gCfg.locSet && gCfg.has(SC_WEATHER) && (sWxNow || (int32_t)(millis() - wxAt) >= 0)) {
      sWxNow = false;
      bool ok = fetchWeather();
      wxAt = millis() + (ok ? 15 : 2) * 60000UL;
    }
    if (!sPaused && gCfg.has(SC_MARKETS) && (sQuotesNow || (int32_t)(millis() - quotesAt) >= 0)) {
      sQuotesNow = false;
      bool open, ok = fetchQuotes(open);
      // with every market closed, look now and then for the next opening
      uint32_t wait = !ok ? 1 : open ? gCfg.quoteMin : max<int>(gCfg.quoteMin, 10);
      quotesAt = millis() + wait * 60000UL;
    }
    sBusy = false;
  }
}

void netBegin() { xTaskCreatePinnedToCore(netTask, "net", 12288, nullptr, 1, nullptr, 0); }
