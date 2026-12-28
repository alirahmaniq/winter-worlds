#pragma once
#include <stdint.h>
#include "esp_partition.h"
// Unpacks character frames on core 0 while core 1 draws the previous one.
struct ActorFrame { uint8_t* packet; uint16_t* sprite; int n; };  // n = -1: nothing to draw
namespace decoder {
bool begin(const esp_partition_t* part, const uint32_t* offsets);
void request(int n);                // start unpacking frame n in the background
void collect();                     // wait for it; it then becomes current()
void reset(int n);                  // drop what is there and unpack n now (new scene)
const ActorFrame& current();
uint32_t lastUs();                  // time the last frame took to unpack
}
