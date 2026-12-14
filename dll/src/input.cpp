#include "cp_input.h"
#include "cp_config.h"
#include "cp_log.h"
#include "cp_menu.h"
#include "cp_overlay.h"
#include "cp_pet.h"

#include <windows.h>

namespace cp {
namespace {

struct Key {
    int vk;
    const char* name;
    bool down = false;
    bool edge = false;
};

Key g_keys[] = {
    {VK_F6, "F6"},
    {VK_F8, "F8"},
    {VK_LEFT, "Left"},
    {VK_RIGHT, "Right"},
    {VK_UP, "Up"},
    {VK_DOWN, "Down"},
    {VK_RETURN, "Enter"},
    {VK_ESCAPE, "Esc"},
    {VK_NUMPAD1, "Num1"},
    {VK_NUMPAD2, "Num2"},
    {VK_NUMPAD3, "Num3"},
    {VK_NUMPAD4, "Num4"},
    {VK_NUMPAD5, "Num5"},
    {VK_NUMPAD6, "Num6"},
    {VK_NUMPAD7, "Num7"},
    {VK_NUMPAD8, "Num8"},
    {VK_NUMPAD9, "Num9"},  // default fetch; FetchHotkey may remap via edge_vk
};

bool edge(int vk) {
    for (auto& k : g_keys)
        if (k.vk == vk) {
            bool e = k.edge;
            k.edge = false;
            return e;
        }
    return false;
}

bool edge_vk(int vk) {
    if (edge(vk)) return true;
    // Configurable FetchHotkey when it is not already in g_keys.
    static SHORT prev[256];
    if (vk <= 0 || vk >= 256) return false;
    for (auto& k : g_keys)
        if (k.vk == vk) return false;  // already handled by edge()
    if (!overlay_game_foreground()) {
        prev[vk] = 0;
        return false;
    }
    SHORT now = GetAsyncKeyState(vk);
    bool e = (now & 0x8000) && !(prev[vk] & 0x8000);
    prev[vk] = now;
    return e;
}

void clear_edges() {
    for (auto& k : g_keys) {
        k.edge = false;
        k.down = false;
    }
}

void poll() {
    // Hotkeys only while the real game window is foreground (reduces AV "keylogger"
    // false positives and avoids acting when another mod/menu owns focus).
    // WndProc subclassing is intentionally avoided: other mods (worldsmith, etc.)
    // also touch the game HWND; GetAsyncKeyState + foreground gate is the safe path.
    if (!overlay_game_foreground()) {
        clear_edges();
        return;
    }
    for (auto& k : g_keys) {
        bool d = (GetAsyncKeyState(k.vk) & 0x8000) != 0;
        if (d && !k.down) k.edge = true;
        k.down = d;
    }
}

void note(const char* name) {
    logi("key %s", name);  // sync — must survive a hard crash before the next async flush
}

}  // namespace

void input_start() {}
void input_stop() {}

void input_tick() {
    poll();
    if (edge(VK_F6)) {
        note("F6");
        menu_toggle();
        logf("menu %s (overlay DrawTextW)", menu_open() ? "OPEN" : "closed");
    }
    if (edge(VK_ESCAPE) && menu_open()) {
        note("Esc");
        menu_toggle();
        logf("menu closed (Esc)");
    }
    // Language is menu-only (no global Tab) — Tab is also a game key (weapon wheel).
    if (edge(VK_F8)) {
        note("F8");
        pet_summon_or_dismiss();
    }
    if (edge(VK_NUMPAD1)) {
        note("Num1");
        pet_cmd_follow();
    }
    if (edge(VK_NUMPAD2)) {
        note("Num2");
        pet_cmd_sit();
    }
    if (edge(VK_NUMPAD3)) {
        note("Num3");
        pet_cmd_come();
    }
    if (edge(VK_NUMPAD4)) {
        note("Num4");
        pet_cmd_attack();
    }
    if (edge(VK_NUMPAD5)) {
        note("Num5");
        pet_cmd_stand_down();
    }
    if (edge(VK_NUMPAD6)) {
        note("Num6");
        pet_cmd_feed();
    }
    if (edge(VK_NUMPAD7)) {
        note("Num7");
        pet_cmd_pet();
    }
    if (edge(VK_NUMPAD8)) {
        note("Num8");
        pet_cmd_carry();
    }
    {
        int fetch_vk = config_get().fetch_hotkey;
        if (fetch_vk <= 0) fetch_vk = VK_NUMPAD9;
        if (edge_vk(fetch_vk)) {
            note("FetchHotkey");
            pet_cmd_fetch();
        }
    }
    menu_tick();
}

}  // namespace cp
