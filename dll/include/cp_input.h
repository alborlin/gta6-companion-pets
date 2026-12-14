#pragma once

namespace cp {

void input_start();
void input_stop();
// Called from script tick: edge-detect keys and dispatch pet/menu actions.
void input_tick();

}  // namespace cp
