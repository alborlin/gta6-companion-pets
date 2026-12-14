#pragma once

namespace cp {

void overlay_start();
void overlay_stop();
void overlay_toast(const char* utf8);
void overlay_set_menu_lines(const char* const* lines, int count, int cursor);
void overlay_set_hud(const char* utf8);
void overlay_show_menu(bool on);

}  // namespace cp
