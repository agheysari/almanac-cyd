// Background task that fetches the weather and the prices.
#pragma once

void netBegin();
void netRefresh(bool weather, bool quotes);  // fetch again now
void netPause(bool on);                      // during a firmware upload
