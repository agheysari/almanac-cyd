#include "feeds.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static float num(JsonVariantConst v, float def = NAN) { return v.is<float>() ? v.as<float>() : def; }

// ---- Open-Meteo ----

void weatherUrl(char* b, size_t n, float lat, float lon) {
  // two decimals, about 1 km: enough for a forecast
  snprintf(b, n,
           "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f"
           "&current=temperature_2m,apparent_temperature,relative_humidity_2m,is_day,weather_code,wind_speed_10m,"
           "wind_gusts_10m,wind_direction_10m&hourly=temperature_2m,precipitation_probability,weather_code&forecast_hours=%d"
           "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max&forecast_days=%d"
           "&timeformat=unixtime&timezone=auto", lat, lon, WX_HOURS, WX_DAYS);
}

void weatherFilter(JsonDocument& f) {
  f["current"] = true;
  f["hourly"] = true;
  f["daily"] = true;
}

bool weatherParse(const JsonDocument& d, Weather& w) {
  JsonObjectConst c = d["current"];
  if (!c["temperature_2m"].is<float>()) return false;
  memset(&w, 0, sizeof(w));
  w.temp = c["temperature_2m"];
  w.feels = num(c["apparent_temperature"], w.temp);
  w.humidity = c["relative_humidity_2m"] | 0;
  w.day = (c["is_day"] | 1) != 0;
  w.cond = condFromWmo(c["weather_code"] | 3);
  w.wind = num(c["wind_speed_10m"], 0);
  w.gust = num(c["wind_gusts_10m"], 0);
  w.dir = num(c["wind_direction_10m"], 0);
  JsonObjectConst h = d["hourly"];
  JsonArrayConst ht = h["temperature_2m"], hr = h["precipitation_probability"], hc = h["weather_code"];
  w.hour0 = h["time"][0] | 0L;
  for (JsonVariantConst v : ht) {
    if (w.nHours >= WX_HOURS || !v.is<float>()) break;  // a gap ends the chart
    w.hTemp[w.nHours] = v;
    w.hRain[w.nHours] = hr[w.nHours] | 0;
    w.hCond[w.nHours] = hc[w.nHours].is<int>() ? condFromWmo(hc[w.nHours]) : CD_COUNT;
    w.nHours++;
  }
  JsonObjectConst y = d["daily"];
  size_t n = y["time"].as<JsonArrayConst>().size();
  for (size_t i = 0; i < n && w.nDays < WX_DAYS; i++) {
    if (!y["temperature_2m_max"][i].is<float>() || !y["temperature_2m_min"][i].is<float>()) continue;
    Weather::Day& o = w.days[w.nDays++];
    o.t = (y["time"][i] | 0L) + 43200;  // noon, clear of clock changes
    o.cond = condFromWmo(y["weather_code"][i] | 3);
    o.hi = y["temperature_2m_max"][i];
    o.lo = y["temperature_2m_min"][i];
    o.rain = y["precipitation_probability_max"][i] | 0;
  }
  return true;
}

// ---- Yahoo Finance ----

void quotesUrl(char* b, size_t n, const Ticker* t) {
  size_t o = snprintf(b, n, "https://query1.finance.yahoo.com/v7/finance/spark?range=1d&interval=15m&symbols=");
  bool first = true;
  for (int i = 0; i < MAX_TICKERS; i++) {
    if (!t[i].symbol[0] || o + 4 * sizeof(t[i].symbol) >= n) continue;
    if (!first) b[o++] = ',';
    first = false;
    for (const char* s = t[i].symbol; *s; s++) {
      if (*s == '^' || *s == '=' || *s == '&') o += snprintf(b + o, n - o, "%%%02X", *s);
      else b[o++] = *s;
    }
    b[o] = 0;
  }
}

void quotesFilter(JsonDocument& f) {
  JsonObject r = f["spark"]["result"][0].to<JsonObject>();
  r["symbol"] = true;
  JsonObject p = r["response"][0].to<JsonObject>();
  for (const char* k : {"currency", "regularMarketPrice", "regularMarketDayHigh", "regularMarketDayLow", "fiftyTwoWeekHigh",
                        "fiftyTwoWeekLow", "chartPreviousClose", "previousClose"})
    p["meta"][k] = true;
  p["meta"]["currentTradingPeriod"]["regular"]["start"] = true;
  p["meta"]["currentTradingPeriod"]["regular"]["end"] = true;
  p["timestamp"] = true;
  p["indicators"]["quote"][0]["close"] = true;
}

int quotesParse(const JsonDocument& d, const Ticker* t, Quote* out, uint32_t ts) {
  int found = 0;
  for (JsonObjectConst r : d["spark"]["result"].as<JsonArrayConst>()) {
    const char* sym = r["symbol"] | "";
    JsonObjectConst p = r["response"][0], m = p["meta"];
    if (!m["regularMarketPrice"].is<float>()) continue;
    Quote q;
    memset(&q, 0, sizeof(q));
    q.ts = ts;
    q.price = m["regularMarketPrice"];
    q.prev = num(m["previousClose"], num(m["chartPreviousClose"], q.price));
    q.hi = num(m["regularMarketDayHigh"], q.price);
    q.lo = num(m["regularMarketDayLow"], q.price);
    q.hi52 = num(m["fiftyTwoWeekHigh"], q.hi);
    q.lo52 = num(m["fiftyTwoWeekLow"], q.lo);
    strlcpy(q.currency, m["currency"] | "", sizeof(q.currency));
    q.start = m["currentTradingPeriod"]["regular"]["start"] | 0L;
    q.end = m["currentTradingPeriod"]["regular"]["end"] | 0L;
    JsonArrayConst cl = p["indicators"]["quote"][0]["close"], tm = p["timestamp"];
    // more points than we keep (markets open all day): take evenly spaced ones, always with the last
    int n = cl.size(), keep = n < SPARK_MAX ? n : SPARK_MAX, k = 0, i = 0;
    long last = 0, first = tm[0] | 0L;
    for (JsonVariantConst v : cl) {
      int want = keep > 1 ? k * (n - 1) / (keep - 1) : n - 1;
      if (i >= want) {
        k++;
        if (v.is<float>()) {  // null when nothing was traded
          q.close[q.n++] = v;
          last = tm[i] | 0L;
        }
      }
      i++;
    }
    // before the first trade of the day the points are yesterday's: draw those full width
    q.today = q.n && first >= q.start;
    q.span = 1;
    if (q.end > q.start && first >= q.start && last > first) q.span = (float)(last - q.start) / (q.end - q.start);
    if (q.span > 1) q.span = 1;
    if (q.span < 0.02f) q.span = 0.02f;
    for (int j = 0; j < MAX_TICKERS; j++)
      if (!strcasecmp(t[j].symbol, sym)) { out[j] = q; found++; }
  }
  return found;
}

void quotesMove(const Ticker* was, const Ticker* now, Quote* q) {
  Quote* old = (Quote*)malloc(sizeof(Quote) * MAX_TICKERS);  // too much for the stack
  if (old) memcpy(old, q, sizeof(Quote) * MAX_TICKERS);
  memset(q, 0, sizeof(Quote) * MAX_TICKERS);
  if (!old) return;  // they are fetched again anyway
  for (int i = 0; i < MAX_TICKERS; i++)
    for (int j = 0; now[i].symbol[0] && j < MAX_TICKERS; j++)
      if (!strcmp(now[i].symbol, was[j].symbol)) { q[i] = old[j]; break; }
  free(old);
}
