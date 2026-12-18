#pragma once

// The HUD's drawing: pure functions of (Graphics, fonts, state, scale). No window, no globals, no game calls.
// All sizes are in HUD units: u = pixels per unit = game client height / 1440, like the game's own HUD.

#include "cp_hud.h"
#include "cp_hud_fonts.h"

#include <string>
#include <vector>

namespace cp {

struct HudToast {
    std::string text;  // UTF-8
    ToastKind kind = ToastKind::Normal;
    bool live = false;
};

struct HudMenu {
    std::vector<std::string> lines;  // "Label" or "Label: value"
    int cursor = 0;
    std::string title, on_word, off_word;  // translated; on/off colour the value
};

struct HudSize {
    int w = 0, h = 0;
};

// The one steady HUD window: room for the panel, the health bar, the scent pill and a three-line message.
HudSize hud_measure_max(float u);
// Menu window for `rows` rows, at most max_h pixels tall. Gives the scroll window that keeps the cursor in view.
HudSize hud_measure_menu(int rows, int cursor, float u, int max_h, int* first_row, int* visible_rows);

// Draws into a w x h surface (hud_measure_max). align_right / align_bottom: which corner the content hugs.
void hud_paint(Gdiplus::Graphics& g, const HudFonts& f, const HudAnim& a, const HudToast& t, float u, int w, int h,
               bool align_right, bool align_bottom, unsigned long long now_ms);
void hud_paint_menu(Gdiplus::Graphics& g, const HudFonts& f, const HudMenu& m, const HudToast& t, float u, int w, int h,
                    int first_row, int visible_rows);

// Height in pixels the message card takes for this text (never more than three lines). For tests.
float hud_toast_height(Gdiplus::Graphics& g, const HudFonts& f, const HudToast& t, float u);

}  // namespace cp
