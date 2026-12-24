#include "sound.h"
#include "app.h"
#include <esp_timer.h>

static const int SAMPLE_US = 50;  // 20 kHz
static TaskHandle_t sTask = nullptr;
static volatile uint8_t sTune = TUNE_OFF;
static int8_t sSine[64];

// One struck-bell note. Notes are short with pauses between them, because this
// loop keeps the processor core busy while it plays.
static void note(float freq, uint32_t ms, float amp) {
  const uint32_t n = ms * 1000 / SAMPLE_US, step = (uint32_t)(freq * 64 * 65536 * SAMPLE_US / 1e6f);
  uint32_t phase = 0;
  int64_t next = esp_timer_get_time();
  float env = amp, decay = expf(-4.0f / n);
  for (uint32_t i = 0; i < n; i++) {
    float a = i < 100 ? env * i / 100 : env;  // soft start, no click
    // the octave above gives it some edge
    int v = 128 + (int)((sSine[(phase >> 16) & 63] * 0.7f + sSine[(phase >> 15) & 63] * 0.3f) * a);
    dacWrite(PIN_SPEAKER, constrain(v, 0, 255));
    phase += step;
    env *= decay;
    next += SAMPLE_US;
    while (esp_timer_get_time() < next) {}
  }
}

static void rest(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }

static void soundTask(void*) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    uint32_t start = millis();
    while (uint8_t t = sTune) {
      // an alarm starts soft and reaches the set volume after 20 s
      float rise = t == TUNE_ALARM ? min(0.2f + (millis() - start) / 25000.0f, 1.0f) : 1;
      float amp = gCfg.volume / 100.0f * rise;
      dacWrite(PIN_SPEAKER, 128);
      if (amp <= 0) rest(500);
      else if (t == TUNE_TIMER) {
        for (int i = 0; i < 3 && sTune == t; i++) { note(1568, 110, amp); rest(70); }
        rest(700);
      } else if (t == TUNE_HOUR) {  // two pips, like a digital watch, and softer than an alarm
        note(2093, 70, amp / 2);
        rest(80);
        if (sTune == t) note(2093, 70, amp / 2);
      } else if (t == TUNE_PRICE) {  // two notes upwards, as soft
        note(1175, 120, amp / 2);
        rest(40);
        if (sTune == t) note(1760, 200, amp / 2);
      } else {
        static const float RISE[] = {784, 988, 1175, 1568};  // G major, upwards
        for (float f : RISE) {
          if (sTune != t) break;
          note(f, 190, amp);
          rest(40);
        }
        rest(700);
      }
      if ((t == TUNE_TEST || t == TUNE_HOUR || t == TUNE_PRICE) && sTune == t) sTune = TUNE_OFF;
      if (sTune != t) start = millis();
    }
    dacDisable(PIN_SPEAKER);
  }
}

void soundBegin() {
  for (int i = 0; i < 64; i++) sSine[i] = (int8_t)(127 * sinf(i * 2 * PI / 64));
  xTaskCreatePinnedToCore(soundTask, "sound", 3072, nullptr, 1, &sTask, 0);
}

void soundPlay(uint8_t tune) {
  sTune = tune;
  if (tune && sTask) xTaskNotifyGive(sTask);
}
