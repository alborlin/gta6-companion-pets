#pragma once

namespace cp {

// Hotkey/menu: set a request flag only (no natives). fetch_tick runs natives on the script thread.
void fetch_cmd_give_or_throw();
void fetch_tick();  // called from pet_tick when pet op is Ready
void fetch_cancel(const char* reason);
bool fetch_active();
void fetch_validate_models();  // kick off lazy validate (one candidate per tick)

}  // namespace cp
