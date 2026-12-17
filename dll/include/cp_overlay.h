#pragma once

#include <windows.h>

namespace cp {

// Icon ids shared with menu.cpp (keep in sync).
enum OverlayIcon : int {
    OverlayIconNone = 0,
    OverlayIconPaw,
    OverlayIconDog,
    OverlayIconCat,
    OverlayIconTag,
    OverlayIconSummon,
    OverlayIconCarry,
    OverlayIconHuman,
    OverlayIconShield,
    OverlayIconBlip,
    OverlayIconHud,
    OverlayIconCar,
    OverlayIconAttack,
    OverlayIconHelp,
    OverlayIconLang,
    OverlayIconAlligator,
};

void overlay_start();
void overlay_stop();
void overlay_toast(const char* utf8, int ms = 2800);
void overlay_set_menu_lines(const char* const* lines, const int* icons, int count, int cursor);
void overlay_set_hud_card(const char* name, const char* state, const char* breed, int species_icon);
void overlay_show_menu(bool on);
void overlay_set_hud_enabled(bool on);
void overlay_set_hud_pos(int pos);  // 0 top left, 1 top centre, 2 top right, 3 bottom right, 4 bottom left, 5 beside the minimap

bool overlay_game_ready();
HWND overlay_game_hwnd();
bool overlay_game_foreground();

}  // namespace cp
