#pragma once
#include <windows.h>

namespace cp {

void watchdog_start();
void watchdog_stop();

// Call from the script tick (PLAYER_PED_ID detour) and overlay paint loop.
void watchdog_beat_script();
void watchdog_beat_overlay();
// End of the script tick: a stall after this is the game not calling us (paused, loading), not a hang.
void watchdog_script_done();
// Milliseconds since the last script tick; 0 before the first one. Lock-free, any thread. The overlay reads it to hide
// the HUD while the game is paused.
unsigned long long watchdog_script_age_ms();

}  // namespace cp
