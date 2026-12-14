#pragma once

#include <windows.h>

namespace cp {

void overlay_start();
void overlay_stop();
void overlay_toast(const char* utf8);  // brief flash in HUD / menu (auto-fades)
void overlay_set_menu_lines(const char* const* lines, int count, int cursor);
void overlay_set_hud(const char* utf8);  // mini HUD lines (name/state/F6); empty = none
void overlay_show_menu(bool on);         // F6: full menu vs compact HUD-only
void overlay_set_hud_enabled(bool on);   // ShowHud ini / menu gate

// Real game main window (not worldsmith/optiscaler/other mod HWNDs). May be null until found.
bool overlay_game_ready();
HWND overlay_game_hwnd();
// True when the captured game window (or its thread) owns the foreground.
bool overlay_game_foreground();

}  // namespace cp
