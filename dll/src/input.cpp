#include "cp_input.h"
#include "cp_config.h"
#include "cp_log.h"
#include "cp_menu.h"
#include "cp_overlay.h"
#include "cp_pet.h"
#include "cp_watch.h"

#include <windows.h>

#include <atomic>

namespace cp {
namespace {

struct Key {
    int vk;
    const char* name;
    bool down = false;                      // key thread only
    std::atomic<ULONGLONG> pressed_at{0};   // set by the key thread, taken by the script tick; 0 = nothing new
};

Key g_keys[] = {
    {VK_F6, "F6"},  // only F-key binding
    {VK_LEFT, "Left"},
    {VK_RIGHT, "Right"},
    {VK_UP, "Up"},
    {VK_DOWN, "Down"},
    {VK_RETURN, "Enter"},
    {VK_ESCAPE, "Esc"},
    {VK_NUMPAD0, "Num0"},  // summon / dismiss
    {VK_NUMPAD1, "Num1"},
    {VK_NUMPAD2, "Num2"},
    {VK_NUMPAD3, "Num3"},
    {VK_NUMPAD4, "Num4"},
    {VK_NUMPAD5, "Num5"},
    {VK_NUMPAD6, "Num6"},
    {VK_NUMPAD7, "Num7"},
    {VK_NUMPAD8, "Num8"},
    {VK_NUMPAD9, "Num9"},  // roam here
    {VK_XBUTTON2, "Mouse5"},  // attack the aimed / locked-on target
    {VK_XBUTTON1, "Mouse4"},  // follow: let go of the target
    {VK_ADD, "NumPlus"},  // search for drugs
    {VK_SUBTRACT, "NumMinus"},  // lethal tackles on/off
    {VK_DECIMAL, "NumDot"},  // dog-attack watcher on/off
    {'V', "V"},  // the game's show-HUD key: the HUD shows with the game's (read by hud_vis.cpp)
};

// A press waits this long for the script tick. Older ones (made while the game was paused) are dropped.
constexpr ULONGLONG kPressLivesMs = 1500;

bool edge(int vk) {
    for (auto& k : g_keys)
        if (k.vk == vk) {
            const ULONGLONG at = k.pressed_at.exchange(0);
            return at && GetTickCount64() - at < kPressLivesMs;
        }
    return false;
}

void poll() {
    // Hotkeys only while the real game window is foreground (reduces AV "keylogger"
    // false positives and avoids acting when another mod/menu owns focus).
    // WndProc subclassing is intentionally avoided: other mods (worldsmith, etc.)
    // also touch the game HWND; GetAsyncKeyState + foreground gate is the safe path.
    if (!overlay_game_foreground()) {
        for (auto& k : g_keys) {
            k.down = false;
            k.pressed_at = 0;
        }
        return;
    }
    for (auto& k : g_keys) {
        const bool d = (GetAsyncKeyState(k.vk) & 0x8000) != 0;
        if (d && !k.down) k.pressed_at = GetTickCount64();
        k.down = d;
    }
}

// The script tick can be as slow as two or three a second, which loses quick taps: so keys are read here.
std::atomic<bool> g_run{false};
HANDLE g_thread = nullptr;

DWORD WINAPI key_thread(LPVOID) {
    while (g_run) {
        poll();
        Sleep(10);
    }
    return 0;
}

void note(const char* name) {
    logi("key %s", name);  // sync — must survive a hard crash before the next async flush
}

}  // namespace

void input_start() {
    if (g_run.exchange(true)) return;
    g_thread = CreateThread(nullptr, 0, key_thread, nullptr, 0, nullptr);
    if (!g_thread) {
        g_run = false;
        logf("input: no key thread (%lu) - keys are read by the script tick", GetLastError());
    }
}
void input_stop() { g_run = false; }

bool input_take(int vk) { return edge(vk); }

void input_tick() {
    if (!g_run) poll();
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
    if (edge(VK_NUMPAD0)) {
        note("Num0");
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
    // Side buttons. Attack only takes a target the player is aiming at or locked on to, never the nearest ped.
    if (edge(VK_XBUTTON2)) {
        note("Mouse5");
        pet_cmd_attack(true);
    }
    if (edge(VK_XBUTTON1)) {
        note("Mouse4");
        pet_cmd_follow();
    }
    if (edge(VK_NUMPAD5)) {
        note("Num5");
        pet_cmd_play();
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
    if (edge(VK_ADD)) {
        note("NumPlus");
        pet_cmd_search();
    }
    if (edge(VK_SUBTRACT)) {
        note("NumMinus");
        pet_toggle_lethal();
    }
    if (edge(VK_DECIMAL)) {
        note("NumDot");
        watch_toggle();
    }
    if (edge(VK_NUMPAD9)) {
        note("Num9");
        pet_cmd_roam();
    }
    menu_tick();
}

}  // namespace cp
