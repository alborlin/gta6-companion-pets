#pragma once

namespace cp {

// Fetch ball: give → throw → pet retrieves → return to hand.
void fetch_cmd_give_or_throw();  // menu / hotkey
void fetch_tick();               // called from pet_tick
void fetch_cancel(const char* reason);
bool fetch_active();
void fetch_validate_models();    // kick off lazy validate (spread across ticks; first give waits)

}  // namespace cp
