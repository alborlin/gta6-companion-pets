#include "cp_input.h"
#include "cp_menu.h"
#include "cp_pet.h"

#include <windows.h>

namespace cp {
namespace {

struct Key {
    int vk;
    bool down = false;
    bool edge = false;
};

Key g_keys[] = {
    {VK_F6}, {VK_F8}, {VK_LEFT}, {VK_RIGHT}, {VK_UP}, {VK_DOWN}, {VK_RETURN}, {VK_TAB},
    {VK_NUMPAD1}, {VK_NUMPAD2}, {VK_NUMPAD3}, {VK_NUMPAD4}, {VK_NUMPAD5}, {VK_NUMPAD6}, {VK_NUMPAD7},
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

void poll() {
    for (auto& k : g_keys) {
        bool d = (GetAsyncKeyState(k.vk) & 0x8000) != 0;
        if (d && !k.down) k.edge = true;
        k.down = d;
    }
}

}  // namespace

void input_start() {}
void input_stop() {}

void input_tick() {
    poll();
    if (edge(VK_F6)) menu_toggle();
    if (edge(VK_F8)) pet_summon_or_dismiss();
    if (edge(VK_NUMPAD1)) pet_cmd_follow();
    if (edge(VK_NUMPAD2)) pet_cmd_sit();
    if (edge(VK_NUMPAD3)) pet_cmd_come();
    if (edge(VK_NUMPAD4)) pet_cmd_attack();
    if (edge(VK_NUMPAD5)) pet_cmd_stand_down();
    if (edge(VK_NUMPAD6)) pet_cmd_feed();
    if (edge(VK_NUMPAD7)) pet_cmd_pet();
    menu_tick();
}

}  // namespace cp
