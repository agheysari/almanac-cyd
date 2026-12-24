// Sun and moon, worked out on the device. No hardware in here.
#pragma once
#include <stdint.h>
#include <time.h>

enum SunDay : uint8_t { SUN_NORMAL = 0, SUN_ALWAYS_UP, SUN_ALWAYS_DOWN };
struct SunTimes {
  uint8_t kind;
  time_t noon, rise, set;   // rise and set are 0 unless kind is SUN_NORMAL
  time_t dawn, dusk;        // civil twilight, 0 if there is none
};
// day: any moment close to local noon on the wanted day
SunTimes sunTimes(double lat, double lon, time_t day);
float sunAltitude(double lat, double lon, time_t t);  // degrees

float moonAge(time_t t);     // degrees the moon is ahead of the sun: 0 new, 90 first quarter, 180 full
inline float moonLit(float age);
time_t moonNext(time_t after, float age);  // when it next reaches that age
const char* moonName(float age);

#include <math.h>
inline float moonLit(float age) { return (1 - cosf(age * (float)M_PI / 180)) / 2; }
