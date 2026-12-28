#pragma once
#include <stdint.h>
namespace audio {
bool begin();              // restores the saved on/off choices and starts the player
void select(int scene);    // fade to this scene's track; it resumes where it stopped
void toggle(int scene);    // pause or resume one scene's track
bool playing(int scene);
void service(uint32_t now);  // call from loop(): saves changed choices
}
