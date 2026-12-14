#pragma once
#include <string>

namespace cp {

struct Config {
    bool disabled = false;       // kill switch: do nothing
    bool safe_mode = false;      // probe/log only, never hook
    unsigned boot_delay_s = 20;  // wait after load before looking for title image
    unsigned image_wait_s = 600; // max wait for larp-image / Scarlett layer
    unsigned title_settle_s = 15; // after first sighting, wait before scan/hook
    float teleport_distance = 50.f;  // warp pet behind player when farther than this (m)
};

// Reads companion-pets.ini next to the DLL and env overrides:
//   COMPANION_PETS_DISABLE=1
//   COMPANION_PETS_SAFE=1
//   COMPANION_PETS_BOOT_DELAY=<seconds>
Config config_load(const std::wstring& dll_dir);

}  // namespace cp
