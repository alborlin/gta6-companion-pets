#include "cp_menu.h"
#include "cp_input.h"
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
    RLook,
    RName,
    RSummon,
    RCarry,
    RRoam,
    RHome,
    RSniff,
    RBoot,
    RInv,
    RBlip,
    RHud,
    RHudPos,
    RVeh,
    RAtk,
    RHelp,
    RCount
};

// Must match OverlayIcon in overlay (0=None …).
enum Icon {
    IPaw = 1,
    IDog,
    ICat,
    ITag,
    ISummon,
    ICarry,
    IHuman,
    IShield,
    IBlip,
    IHud,
    ICar,
    IAttack,
    IHelp,
    ILang,
    IAlligator
};

const char* row_name(int row) {
    switch (row) {
        case RLang:
            return "lang";
        case RSpecies:
            return "species";
        case RLook:
            return "look";
        case RBreed:
            return "breed";
        case RName:
            return "name";
        case RSummon:
            return "summon";
        case RCarry:
            return "carry";
        case RRoam:
            return "roam";
        case RHome:
            return "home";
        case RSniff:
            return "sniff";
        case RBoot:
            return "spawn_on_boot";
        case RInv:
            return "invincible";
        case RBlip:
            return "blip";
        case RHudPos:
            return "hud_pos";
        case RHud:
            return "hud";
        case RVeh:
            return "vehicle";
        case RAtk:
            return "attack";
        case RHelp:
            return "help";
        default:
            return "?";
    }
}

int species_icon(Species sp) {
    if (sp == Species::Cat) return ICat;
    if (sp == Species::Alligator) return IAlligator;
    return IDog;
}

const char* species_label(Lang lang, Species sp) {
    if (sp == Species::Cat) return tr(lang, "species_cat");
    if (sp == Species::Alligator) return tr(lang, "species_alligator");
    return tr(lang, "species_dog");
}

}  // namespace

void menu_toggle() {
    g_open = !g_open;
    for (int vk : {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN}) input_take(vk);  // pressed before: not for the menu
    overlay_show_menu(g_open);
    logf("menu: %s", g_open ? "OPEN" : "closed");
}

bool menu_open() { return g_open; }

void menu_tick() {
    if (!g_open) return;
    auto& s = pet_settings();
    auto& st = pet_state();
    if (input_take(VK_UP)) {
        logf("key Up (menu) row %d -> %d", g_cursor, (g_cursor + RCount - 1) % RCount);
        g_cursor = (g_cursor + RCount - 1) % RCount;
    }
    if (input_take(VK_DOWN)) {
        logf("key Down (menu) row %d -> %d", g_cursor, (g_cursor + 1) % RCount);
        g_cursor = (g_cursor + 1) % RCount;
    }
    bool left = input_take(VK_LEFT);
    bool right_key = input_take(VK_RIGHT);
    bool enter = input_take(VK_RETURN);
    bool right = right_key || enter;
    if (left) logf("key Left (menu) row=%s", row_name(g_cursor));
    if (right_key) logf("key Right (menu) row=%s", row_name(g_cursor));
    if (enter) logf("key Enter (menu) row=%s", row_name(g_cursor));
    if (!(left || right)) return;

    switch (g_cursor) {
        case RLang:
            s.set_lang(lang_toggle(s.lang_enum()));
            pet_save_now();  // persist immediately — Tab hotkey removed (game weapon wheel)
            logf("menu action: lang -> %s (saved)", lang_str(s.lang_enum()));
            break;
        case RSpecies: {
            Species before = s.species_enum();
            pet_toggle_species(st, s);
            pet_dirty() = true;
            logf("menu action: species %s -> %s", species_key(before), species_key(s.species_enum()));
            break;
        }
        case RLook:
            pet_look_step(left ? -1 : 1);
            break;
        case RBreed: {
            auto& b0 = pet_breed(st, s);
            pet_cycle_breed(st, s, left ? -1 : 1);
            pet_dirty() = true;
            logf("menu action: breed %s -> %s", b0.id, pet_breed(st, s).id);
            break;
        }
        case RName: {
            std::string before = pet_name(st, s);
            pet_cycle_name(st, s, left ? -1 : 1);
            pet_dirty() = true;
            logf("menu action: name %s -> %s", before.c_str(), pet_name(st, s));
            break;
        }
        case RSummon:
            if (right) {
                logf("menu action: summon/dismiss");
                pet_summon_or_dismiss();
            } else
                logf("menu action: summon ignored (Left)");
            break;
        case RCarry:
            if (right) {
                logf("menu action: carry toggle");
                pet_cmd_carry();
            } else
                logf("menu action: carry ignored (Left)");
            break;
        case RRoam:
            if (right) {
                logf("menu action: roam here");
                pet_cmd_roam();
            } else
                logf("menu action: roam ignored (Left)");
            break;
        case RHome:
            pet_toggle_home();
            break;
        case RSniff:
            s.sniff = !s.sniff;
            pet_dirty() = true;
            logf("menu action: sniff -> %d", (int)s.sniff);
            break;
        case RBoot:
            s.spawn_on_boot = !s.spawn_on_boot;
            pet_dirty() = true;
            logf("menu action: spawn_on_boot -> %d", (int)s.spawn_on_boot);
            break;
        case RInv:
            s.invincible = !s.invincible;
            pet_apply_invincible();
            pet_dirty() = true;
            logf("menu action: invincible -> %d", (int)s.invincible);
            break;
        case RBlip:
            s.blip = !s.blip;
            pet_dirty() = true;
            logf("menu action: blip -> %d", (int)s.blip);
            break;
        case RHudPos:
            s.hud_pos = (s.hud_pos + (left ? 5 : 1)) % 6;
            pet_dirty() = true;
            logf("menu action: hud_pos -> %d", s.hud_pos);
            break;
        case RHud:
            s.hud = !s.hud;
            pet_dirty() = true;
            logf("menu action: hud -> %d", (int)s.hud);
            break;
        case RVeh:
            s.vehicle_passenger = !s.vehicle_passenger;
            pet_dirty() = true;
            logf("menu action: vehicle_passenger -> %d", (int)s.vehicle_passenger);
            break;
        case RAtk:
            s.attack_enabled = !s.attack_enabled;
            pet_dirty() = true;
            logf("menu action: attack_enabled -> %d", (int)s.attack_enabled);
            break;
        case RHelp:
            logf("menu action: help row (display only) — F6/Num0/Numpad1-9");
            overlay_toast(tr(s.lang_enum(), "help_keys"));
            break;
        default:
            logf("menu action: refused unknown row %d", g_cursor);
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
        case Mode::Roaming:
            return tr(lang, "status_roaming");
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

    char lines[RCount][160];
    int icons[RCount];
    snprintf(lines[RLang], 160, "%s", tr(lang, "lang_toggle"));
    icons[RLang] = ILang;
    snprintf(lines[RSpecies], 160, "%s", species_label(lang, s.species_enum()));
    icons[RSpecies] = species_icon(s.species_enum());
    snprintf(lines[RBreed], 160, "%s: %s", tr(lang, "breed"), breed_label(b, lang_str(lang)));
    icons[RBreed] = IPaw;
    char look[32];
    pet_look_label(look, sizeof(look));
    snprintf(lines[RLook], 160, "%s: %s", tr(lang, "look"), look);
    icons[RLook] = IPaw;
    snprintf(lines[RName], 160, "%s: %s", tr(lang, "name"), pet_name(st, s));
    icons[RName] = ITag;
    snprintf(lines[RSummon], 160, "%s", st.mode == Mode::Dismissed ? tr(lang, "adopt") : tr(lang, "dismiss"));
    icons[RSummon] = ISummon;
    snprintf(lines[RCarry], 160, "%s", tr(lang, "cmd_carry"));
    icons[RCarry] = ICarry;
    snprintf(lines[RRoam], 160, "%s", tr(lang, "cmd_roam"));
    icons[RRoam] = IPaw;
    snprintf(lines[RHome], 160, "%s", tr(lang, pet_at_home() ? "home_remove" : "home_add"));
    icons[RHome] = IPaw;
    snprintf(lines[RSniff], 160, "%s: %s", tr(lang, "opt_sniff"), s.sniff ? on : off);
    icons[RSniff] = IPaw;
    snprintf(lines[RBoot], 160, "%s: %s", tr(lang, "opt_boot"), s.spawn_on_boot ? on : off);
    icons[RBoot] = ISummon;
    snprintf(lines[RInv], 160, "%s: %s", tr(lang, "opt_invincible"), s.invincible ? on : off);
    icons[RInv] = IShield;
    snprintf(lines[RBlip], 160, "%s: %s", tr(lang, "opt_blip"), s.blip ? on : off);
    icons[RBlip] = IBlip;
    snprintf(lines[RHud], 160, "%s: %s", tr(lang, "opt_hud"), s.hud ? on : off);
    icons[RHud] = IHud;
    char pos_key[] = "hud_pos_0";
    pos_key[8] = static_cast<char>('0' + s.hud_pos);
    snprintf(lines[RHudPos], 160, "%s: %s", tr(lang, "opt_hud_pos"), tr(lang, pos_key));
    icons[RHudPos] = IHud;
    snprintf(lines[RVeh], 160, "%s: %s", tr(lang, "opt_vehicle"), s.vehicle_passenger ? on : off);
    icons[RVeh] = ICar;
    snprintf(lines[RAtk], 160, "%s: %s", tr(lang, "opt_attack"), s.attack_enabled ? on : off);
    icons[RAtk] = IAttack;
    snprintf(lines[RHelp], 160, "%s", tr(lang, "help_keys"));
    icons[RHelp] = IHelp;

    // Only push full menu content while open so the overlay HWND sizes from real rows (not HUD 280x96).
    if (g_open) {
        const char* ptrs[RCount];
        for (int i = 0; i < RCount; i++) ptrs[i] = lines[i];
        overlay_set_menu_lines(ptrs, icons, RCount, g_cursor);
    }
    overlay_show_menu(g_open);

    bool hud_ok = config_get().show_hud && s.hud;
    overlay_set_hud_enabled(hud_ok);
    int icon = species_icon(s.species_enum());
    overlay_set_hud_pos(s.hud_pos);
    overlay_set_menu_words(tr(lang, "hud_menu_title"), on, off);
    HudState hud;  // present = false: no pet out, nothing but messages
    if (st.mode != Mode::Dismissed) {
        const char* nm = pet_name(st, s);
        hud.present = true;
        hud.species_icon = icon;
        hud.name = nm && *nm ? nm : "Companion";
        const char* mode_key = "hud_following";
        switch (st.mode) {
            case Mode::Staying: hud.mode = HudMode::Staying, mode_key = "hud_staying"; break;
            case Mode::Coming: hud.mode = HudMode::Coming, mode_key = "hud_coming"; break;
            case Mode::Roaming: hud.mode = HudMode::Roaming, mode_key = "hud_roaming"; break;
            case Mode::Attacking: hud.mode = HudMode::Attacking, mode_key = "hud_attacking"; break;
            case Mode::Vehicle: hud.mode = HudMode::Vehicle, mode_key = "hud_vehicle"; break;
            case Mode::EnteringVehicle: hud.mode = HudMode::EnteringVehicle, mode_key = "hud_entering"; break;
            case Mode::Carried: hud.mode = HudMode::Carried, mode_key = "hud_carried"; break;
            case Mode::Spawning: hud.mode = HudMode::Spawning, mode_key = "hud_spawning"; break;
            default: hud.mode = HudMode::Following; break;
        }
        hud.mode_label = tr(lang, mode_key);
        const int stance = pet_defend_state();
        hud.stance = stance == 2 ? HudStance::AttacksOff : stance == 1 ? HudStance::Passive : HudStance::Defending;
        hud.stance_label = tr(lang, stance == 2 ? "hud_attacks_off" : stance == 1 ? "hud_passive" : "hud_defending");
        hud.lethal = pet_lethal();
        hud.tackle_label = tr(lang, hud.lethal ? "hud_lethal" : "hud_hold");
        // Health takes native calls: ten times a second is plenty for a bar.
        static bool hurt = false;
        static float health = 1.f;
        static ULONGLONG health_at = 0;
        if (GetTickCount64() - health_at > 100) {
            health_at = GetTickCount64();
            hurt = pet_hurt();
            health = pet_health_fraction();
        }
        hud.hurt = hurt;
        hud.hurt_label = tr(lang, "hud_hurt");
        hud.health = health;
        // Where the scent is takes a few native calls: every 300 ms is plenty.
        static int phase = 0, dir = 0;
        static float metres = 0.f;
        static const char* drug = nullptr;
        static ULONGLONG sniff_at = 0;
        if (GetTickCount64() - sniff_at > 300) {
            sniff_at = GetTickCount64();
            pet_sniff_info(&phase, &metres, &dir, &drug);
        }
        if (phase > 0) {
            hud.sniff = phase == 1 ? HudSniff::Searching : phase == 3 ? HudSniff::Found : HudSniff::Going;
            hud.sniff_label = tr(lang, phase == 1 ? "hud_searching" : phase == 3 ? "hud_found" : "hud_scent");
            hud.sniff_m = metres;
            hud.sniff_dir = dir == 1 ? HudDir::Behind : dir == 2 ? HudDir::Left : dir == 3 ? HudDir::Right : HudDir::Ahead;
            if (drug) hud.drug = drug;
        }
    }
    overlay_set_hud_state(hud);
}

}  // namespace cp
