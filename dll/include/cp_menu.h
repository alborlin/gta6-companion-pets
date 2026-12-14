#pragma once

namespace cp {

void menu_toggle();
bool menu_open();
void menu_tick();  // handles navigation when open; draws via overlay
void menu_draw();

}  // namespace cp
