#pragma once
typedef int SemaphoreHandle_t;
#define portMAX_DELAY 0
// counts, so a lock taken twice is noticed
void xSemaphoreTake(int, int);
void xSemaphoreGive(int);
