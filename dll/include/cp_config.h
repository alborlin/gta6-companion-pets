#pragma once
#include <string>

namespace cp {

struct Config {
    bool disabled = false;       // kill switch: do nothing
    bool safe_mode = false;      // probe/log only, never hook
    unsigned boot_delay_s = 20;  // wait after load before looking for title image
    unsigned image_wait_s = 600; // max wait for larp-image / Scarlett layer
    unsigned title_settle_s = 15; // after first sighting, wait before scan/hook
    float teleport_distance = 50.f;  // warp pet behind player when farther than this (m)
    int whistle_volume = 50;     // the whistle of the follow order, 0 (none) to 100
    int idle_bark_s = 30;        // the dog's own barking: at most one bark this often (s); 0 = as often as the game likes
    float search_radius = 20.f;  // Search (Num+): look for drugs within this many meters of the player
    float roam_radius = 8.f;      // Roam (Num9): wander within this many meters of the spot
    float roam_wait_s = 8.f;      // Roam: seconds the pet idles between walks
    bool show_hud = true;            // mini corner HUD when menu closed (ShowHud=0 hides it)
    // Vehicle hitch attach offsets (meters, vehicle-local). 0 = auto compute from seat bone.
    float veh_seat_offset_x = 0.f;
    float veh_seat_offset_y = 0.f;
    float veh_seat_offset_z = 0.f;
    bool attack_lethal = true;   // ApplyDamage / combat mods while attacking
    float attack_dps = 45.f;     // damage per second applied in melee range
    bool auto_defend = true;     // attack the closest ped that is fighting the player when the pet has no target
    bool attack_hold = true;     // police-dog style: target kept alive while the pet holds it
    bool attack_charge = false;   // use the game's animal charge attack (TASK_COMBAT_ANIMAL_CHARGE_PED), else TASK_COMBAT_PED
    bool watch_auto = false;     // watcher: start by itself when a game dog near the player attacks
    int hold_kill_below = 50;    // hold mode: a pin kills a target under this health, spares it at or above; 0 = never
    bool hold_force_pin = true;  // hold mode: order the first pin of a send instead of waiting for the AI to pick it
    bool hold_fast_pin = true;   // hold mode: weaken the target to under half health on contact, so the pin comes early
    bool hold_takedown = false;  // hold mode: knock the target out when reached (TASK_KNOCKED_OUT; drops it to 10 hp)
    float hold_seconds = 120.f;  // hold mode: give up after this long (Mouse4 makes it let go sooner)
    // Foreground window title must contain this (case-insensitive) to show overlay / accept hotkeys.
    // Empty = always show (legacy). Default "Americas" for larp title.
    std::string overlay_window_match = "Americas";
};

const Config& config_get();
void config_set_runtime(const Config& c);

Config config_load(const std::wstring& dll_dir);

}  // namespace cp
