// When the HUD is shown, faded or hidden, decided on the script tick and handed to the overlay.
//
// The game's own HUD (health, stamina and the minimap) cannot be read: no native says whether it is up. So this
// follows the same triggers the player sees it react to, tested in game on 2026-12-17:
//   shown:  the show-HUD key (V, the pad's d-pad down), the player's health or stamina going down, aiming, combat,
//           and the pet fighting, sniffing or hurt
//   faded:  none of those for kQuietMs (the game's HUD fades about 10 s after V)
//   hidden: loading screen, screen faded out, or the gameplay camera off (cutscenes, scripted cameras)
// The pause menu and map stop the script tick altogether; the overlay hides by itself then (watchdog_script_age_ms).
#include "cp_hud_vis.h"
#include "cp_input.h"
#include "cp_invoker.h"
#include "cp_log.h"
#include "cp_natives.h"
#include "cp_overlay.h"
#include "cp_pet.h"

#include <windows.h>

#include <cstdint>
#include <vector>

namespace cp {
namespace {

constexpr ULONGLONG kReadMs = 100;       // native reads ten times a second
constexpr ULONGLONG kQuietMs = 10000;    // shown this long after the last trigger
constexpr ULONGLONG kCameraOffMs = 500;  // the gameplay camera off this long = a cutscene, not a blink

constexpr uint64_t kGameplayCamRendering = 0xB7CB1BED799F158Eull;  // IS_GAMEPLAY_CAM_RENDERING
constexpr uint64_t kAimCamActive = 0x46F61F889670BA90ull;          // IS_AIM_CAM_ACTIVE
constexpr uint64_t kPedStamina = 0x76C5574A88A5E358ull;            // _GET_PED_STAMINA

// A query native with no arguments: -1 when the game does not have it or it faulted.
int ask(uint64_t id) {
    if (!native_exists(id)) return -1;
    native_init(id);
    uint64_t* r = native_call();
    if (native_last_fault()) return -1;
    return ret_bool(r) ? 1 : 0;
}

// The player's stamina, or a negative number when it cannot be read.
float stamina(Ped p) {
    if (!native_exists(kPedStamina)) return -1.f;
    std::vector<uint64_t> buf;
    push_entity(buf, p);
    native_init(kPedStamina);
    for (auto c : buf) native_push64(c);
    uint64_t* r = native_call();
    if (native_last_fault()) return -1.f;
    return ret_f32(r);
}

}  // namespace

void hud_visibility_tick() {
    static ULONGLONG read_at = 0, active_at = 0, camera_off_since = 0;
    static int last_health = -1;
    static float last_stamina = -1.f;
    static bool hidden = false;
    static int shown_as = -1;
    static const char* why = "start";

    const ULONGLONG now = GetTickCount64();
    if (!active_at) active_at = now;  // shown when the game starts
    auto active = [&](const char* reason) {
        if (now - active_at > 1000) why = reason;  // name the trigger that brought it back, not every repeat
        active_at = now;
    };
    if (input_take('V')) active("V");

    if (now - read_at >= kReadMs) {
        read_at = now;
        const Ped player = natives::player_ped();
        const int camera = ask(kGameplayCamRendering);
        if (camera != 0) camera_off_since = 0;
        else if (!camera_off_since) camera_off_since = now;
        const bool loading = !natives::in_game();  // loading screen, or not faded in
        const bool cutscene = camera_off_since && now - camera_off_since >= kCameraOffMs;
        const bool hide = loading || cutscene;
        if (hide && !hidden) why = loading ? "loading or faded out" : "gameplay camera off";
        if (!hide && hidden) active("back in play");  // the game's HUD comes back after a cutscene too
        hidden = hide;

        if (player.valid() && !hidden) {
            const int health = natives::get_entity_health(player);
            if (last_health >= 0 && health < last_health) active("player health down");
            last_health = health;
            const float st = stamina(player);
            if (st >= 0.f && last_stamina >= 0.f && st < last_stamina - 0.5f) active("player stamina down");
            last_stamina = st;
            if (ask(kAimCamActive) == 1) active("aiming");
            if (natives::is_ped_in_combat(player, Entity{})) active("combat");
            const Mode mode = pet_state().mode;
            if (mode == Mode::Attacking) active("pet fighting");
            int phase = 0, dir = 0;
            float metres = 0.f;
            const char* drug = nullptr;
            if (pet_sniff_info(&phase, &metres, &dir, &drug)) active("pet sniffing");
            if (pet_hurt()) active("pet hurt");
        }
    }

    const int v = hidden ? 2 : now - active_at < kQuietMs ? 0 : 1;
    if (v != shown_as) {
        static const char* const kName[] = {"shown", "faded", "hidden"};
        logf("hud: %s (%s)", kName[v], v == 1 ? "quiet for 10 s" : why);
        shown_as = v;
    }
    overlay_set_visibility(v);
}

}  // namespace cp
