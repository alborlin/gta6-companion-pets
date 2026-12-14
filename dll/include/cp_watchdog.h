#pragma once
#include <windows.h>

namespace cp {

void watchdog_start();
void watchdog_stop();

// Call from the script tick (PLAYER_PED_ID detour) and overlay paint loop.
void watchdog_beat_script();
void watchdog_beat_overlay();

}  // namespace cp
