#pragma once

#include <windows.h>

#include "cp_hud.h"

namespace cp {

// Icon ids shared with menu.cpp (keep in sync). The HUD uses the species ones; menu rows no longer draw icons.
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
void overlay_toast_kind(const char* utf8, ToastKind kind, int ms = 2800);  // the kind colours the message's tab
void overlay_set_menu_lines(const char* const* lines, const int* icons, int count, int cursor);
void overlay_set_menu_words(const char* title, const char* on_word, const char* off_word);  // translated
void overlay_set_hud_state(const HudState& s);  // every script tick; copies and returns
// 0 shown, 1 faded (quiet for a while: dimmed, back to full for a change or a message), 2 hidden (cutscene, loading:
// nothing but the menu). The overlay also hides by itself while the script tick has stopped (pause menu, map).
void overlay_set_visibility(int v);
void overlay_show_menu(bool on);
void overlay_set_hud_enabled(bool on);
void overlay_set_hud_pos(int pos);  // 0 top left, 1 top centre, 2 top right, 3 bottom right, 4 bottom left, 5 beside the minimap

bool overlay_game_ready();
HWND overlay_game_hwnd();
bool overlay_game_foreground();

}  // namespace cp
