#pragma once
#include <stdint.h>
namespace greeting {
// Styles: 0 ice crystals, 1 fireworks, 2 confetti, 3 shooting stars.
bool start(uint32_t at, int style);           // plays once from this time; false if one is already showing
void stop();
bool active(uint32_t now);
void sparkle(uint16_t* fb, uint32_t now);   // draw before the character
void message(uint16_t* fb, uint32_t now);     // draw after the snow
}
