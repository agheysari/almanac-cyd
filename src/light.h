// The light sensor on the front of the board (GPIO34).
#pragma once
#include <stdint.h>

void lightBegin();
void lightLoop();    // call on every loop
int lightMv();       // averaged, in millivolts: low in a bright room, high in the dark
