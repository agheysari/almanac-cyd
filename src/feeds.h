// Reads the answers of the data services. No network in here, see net.cpp.
#pragma once
#include <ArduinoJson.h>
#include "model.h"

void weatherUrl(char* b, size_t n, float lat, float lon);
void weatherFilter(JsonDocument& f);
bool weatherParse(const JsonDocument& d, Weather& w);

void quotesUrl(char* b, size_t n, const Ticker* t);
void quotesFilter(JsonDocument& f);
void quotesMove(const Ticker* was, const Ticker* now, Quote* q);  // the list changed: prices stay with their symbols
int quotesParse(const JsonDocument& d, const Ticker* t, Quote* q, uint32_t ts);  // number of prices found
