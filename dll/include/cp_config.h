#pragma once
#include <string>

namespace cp {

struct Config {
    bool disabled = false;     // kill switch: do nothing
    bool safe_mode = false;    // probe/log only, never hook
    unsigned boot_delay_s = 15;  // wait after load before looking for game image
    unsigned image_wait_s = 600; // max wait for larp-image / layer module
};

// Reads companion-pets.ini next to the DLL and env overrides:
//   COMPANION_PETS_DISABLE=1
//   COMPANION_PETS_SAFE=1
//   COMPANION_PETS_BOOT_DELAY=<seconds>
Config config_load(const std::wstring& dll_dir);

}  // namespace cp
