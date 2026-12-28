#pragma once
#include <stdint.h>
namespace ui {
void show(uint32_t now);            // show the dots and the note, then fade them out after two seconds
bool visible();
bool onNote(int x, int y);          // finger on the music note (larger than the drawn icon)
void draw(uint16_t* fb, int page, bool playing, uint32_t now);
}
