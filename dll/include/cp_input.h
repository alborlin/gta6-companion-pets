#pragma once

namespace cp {

void input_start();
void input_stop();
// Called from script tick: edge-detect keys and dispatch pet/menu actions.
void input_tick();
// True once for each press of one of the keys in input.cpp's list. Script tick only.
bool input_take(int vk);

}  // namespace cp
