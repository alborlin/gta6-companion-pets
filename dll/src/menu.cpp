#include "cp_menu.h"
#include "cp_breeds.h"
#include "cp_config.h"
#include "cp_i18n.h"
#include "cp_log.h"
#include "cp_overlay.h"
#include "cp_pet.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <windows.h>

namespace cp {
namespace {

bool g_open = false;
int g_cursor = 0;

enum Row {
    RLang,
    RSpecies,
    RBreed,
    RName,
    RSummon,
    RCarry,
    RTestHuman,
    RInv,
    RBlip,
    RHud,
    RVeh,
    RAtk,
    RHelp,
    RCount
};

bool edge_key(int vk) {
    static SHORT prev[256];
    // Same foreground gate as input.cpp — no global key polling when game is not focused.
    if (!overlay_game_foreground()) {
        memset(prev, 0, sizeof(prev));
        return false;
    }
    SHORT now = GetAsyncKeyState(vk);
    bool e = (now & 0x8000) && !(prev[vk] & 0x8000);
    prev[vk] = now;
    return e;
}

}  // namespace

void menu_toggle() {
    g_open = !g_open;
    overlay_show_menu(g_open);
}

bool menu_open() { return g_open; }

void menu_tick() {
    if (!g_open) return;
    auto& s = pet_settings();
    auto& st = pet_state();
    if (edge_key(VK_UP)) {
        logf("key Up (menu)");
        g_cursor = (g_cursor + RCount - 1) % RCount;
    }
    if (edge_key(VK_DOWN)) {
        logf("key Down (menu)");
        g_cursor = (g_cursor + 1) % RCount;
    }
    bool left = edge_key(VK_LEFT);
    bool right_key = edge_key(VK_RIGHT);
    bool enter = edge_key(VK_RETURN);
    bool right = right_key || enter;
    if (left) logf("key Left (menu)");
    if (right_key) logf("key Right (menu)");
    if (enter) logf("key Enter (menu)");
    switch (g_cursor) {
        case RLang:
            if (left || right) {
                s.set_lang(lang_toggle(s.lang_enum()));
                pet_dirty() = true;
            }
            break;
        case RSpecies:
            if (left || right) {
                pet_toggle_species(st, s);
                pet_dirty() = true;
            }
            break;
        case RBreed:
            if (left) {
                pet_cycle_breed(st, s, -1);
                pet_dirty() = true;
            }
            if (right) {
                pet_cycle_breed(st, s, 1);
                pet_dirty() = true;
            }
            break;
        case RName:
            if (left) {
                pet_cycle_name(st, s, -1);
                pet_dirty() = true;
            }
            if (right) {
                pet_cycle_name(st, s, 1);
                pet_dirty() = true;
            }
            break;
        case RSummon:
            if (right) pet_summon_or_dismiss();
            break;
        case RCarry:
            if (right) pet_cmd_carry();
            break;
        case RTestHuman:
            if (right) pet_test_spawn_human();
            break;
        case RInv:
            if (left || right) {
                s.invincible = !s.invincible;
                pet_dirty() = true;
            }
            break;
        case RBlip:
            if (left || right) {
                s.blip = !s.blip;
                pet_dirty() = true;
            }
            break;
        case RHud:
            if (left || right) {
                s.hud = !s.hud;
                pet_dirty() = true;
            }
            break;
        case RVeh:
            if (left || right) {
                s.vehicle_passenger = !s.vehicle_passenger;
                pet_dirty() = true;
            }
            break;
        case RAtk:
            if (left || right) {
                s.attack_enabled = !s.attack_enabled;
                pet_dirty() = true;
            }
            break;
        default:
            break;
    }
}

const char* mode_label(Lang lang, const PetState& st) {
    switch (st.mode) {
        case Mode::Following:
            return tr(lang, "status_following");
        case Mode::Staying:
            return tr(lang, "status_staying");
        case Mode::Coming:
            return tr(lang, "status_coming");
        case Mode::Attacking:
            return tr(lang, "status_attacking");
        case Mode::Vehicle:
        case Mode::EnteringVehicle:
            return tr(lang, "status_vehicle");
        case Mode::Carried:
            return tr(lang, "status_carried");
        case Mode::Spawning:
            return tr(lang, "status_spawning");
        case Mode::Dismissed:
        default:
            return tr(lang, "status_dismissed");
    }
}

void menu_draw() {
    auto& s = pet_settings();
    auto& st = pet_state();
    Lang lang = s.lang_enum();
    auto& b = pet_breed(st, s);
    const char* on = tr(lang, "on");
    const char* off = tr(lang, "off");

    // Menu lines only matter when F6 opens the panel.
    char lines[RCount][160];
    snprintf(lines[RLang], 160, "%s", tr(lang, "lang_toggle"));
    snprintf(lines[RSpecies], 160, "%s",
             s.species_enum() == Species::Dog ? tr(lang, "species_dog") : tr(lang, "species_cat"));
    snprintf(lines[RBreed], 160, "%s: %s", tr(lang, "breed"), breed_label(b, lang_str(lang)));
    snprintf(lines[RName], 160, "%s: %s", tr(lang, "name"), pet_name(st, s));
    snprintf(lines[RSummon], 160, "%s", st.mode == Mode::Dismissed ? tr(lang, "adopt") : tr(lang, "dismiss"));
    snprintf(lines[RCarry], 160, "%s", tr(lang, "cmd_carry"));
    snprintf(lines[RTestHuman], 160, "%s", tr(lang, "test_spawn_human"));
    snprintf(lines[RInv], 160, "%s: %s", tr(lang, "opt_invincible"), s.invincible ? on : off);
    snprintf(lines[RBlip], 160, "%s: %s", tr(lang, "opt_blip"), s.blip ? on : off);
    snprintf(lines[RHud], 160, "%s: %s", tr(lang, "opt_hud"), s.hud ? on : off);
    snprintf(lines[RVeh], 160, "%s: %s", tr(lang, "opt_vehicle"), s.vehicle_passenger ? on : off);
    snprintf(lines[RAtk], 160, "%s: %s", tr(lang, "opt_attack"), s.attack_enabled ? on : off);
    snprintf(lines[RHelp], 160, "%s", tr(lang, "help_keys"));

    const char* ptrs[RCount];
    for (int i = 0; i < RCount; i++) ptrs[i] = lines[i];
    overlay_set_menu_lines(ptrs, RCount, g_cursor);
    overlay_show_menu(g_open);

    // Mini HUD when menu closed: name, state, F6 hint (gated by ShowHud + menu option).
    bool hud_ok = config_get().show_hud && s.hud;
    overlay_set_hud_enabled(hud_ok);
    if (hud_ok) {
        char hud[256];
        snprintf(hud, sizeof(hud), "%s\n%s\nF6", pet_name(st, s), mode_label(lang, st));
        overlay_set_hud(hud);
    } else {
        overlay_set_hud("");
    }
}

}  // namespace cp
