#pragma once
#include <windows.h>
#include "cp_config.h"
#include "cp_persist.h"
#include "cp_types.h"
#include <string>

namespace cp {

enum class Mode {
    Dismissed,
    Following,
    Staying,
    Coming,
    Attacking,
    Vehicle,
    Spawning,
    Carried,
    EnteringVehicle,
    Roaming  // wanders around roam_center (Num9); no follow / teleport / vehicle
};

struct PetState {
    Ped ped{};
    int32_t blip = 0;
    Mode mode = Mode::Dismissed;
    size_t breed_idx = 0;
    size_t name_idx = 0;
    ULONGLONG last_feed = 0, last_pet = 0, last_need = 0, last_follow = 0;
    ULONGLONG last_veh_try = 0, last_teleport = 0, far_since = 0;
    ULONGLONG attack_since = 0, last_attack_task = 0;
    bool in_vehicle = false;
    bool carried = false;
    bool veh_hitch = false;   // attached to vehicle (seat warp failed)
    bool veh_escort = false;  // hidden; reappear when player exits
    int veh_seat = -1;
    int veh_attempts = 0;
    Vehicle veh{};
    Entity attack_target{};
    Vector3 roam_center{};
    ULONGLONG last_roam_task = 0;
    std::string status;
};

void pet_init(PetState& st, Settings& s);
void pet_set_data_dir(const std::wstring& dll_dir);
void pet_save_now();  // immediate settings_save (e.g. language change)
void pet_apply_config(const Config& cfg);
const Breed& pet_breed(const PetState& st, const Settings& s);
const char* pet_name(const PetState& st, const Settings& s);
bool pet_alive(const PetState& st);

void pet_cycle_breed(PetState& st, Settings& s, int dir);
void pet_cycle_name(PetState& st, Settings& s, int dir);
void pet_toggle_species(PetState& st, Settings& s);

void pet_summon_or_dismiss();
void pet_test_spawn_human();  // debug: spawn ambient_malebody
void pet_cmd_follow();
void pet_cmd_sit();
void pet_cmd_come();
void pet_cmd_attack(bool aimed_only = false);  // aimed_only: only the free-aim target
void pet_look_step(int dir);              // menu: the next or previous look of this breed
void pet_look_label(char* out, size_t n);  // "3 of 8"
void pet_cmd_play();  // Numpad 5: hand the player a flying disc and let the game's own dog behaviour react to it
void pet_sniff_label(char* out, size_t n);  // "On a scent: 8 m, left"; empty = not looking for drugs
// The same for the HUD, in parts. phase: 0 none, 1 searching, 2 on a scent, 3 found. dir: 0 ahead, 1 behind, 2 left,
// 3 right of the camera. drug: its name once there is a find, else null. False = not sniffing.
bool pet_sniff_info(int* phase, float* metres, int* dir, const char** drug);
int pet_defend_state();       // 0 defends by itself, 1 passive (AutoDefend off or called off), 2 attacks switched off
float pet_health_fraction();  // 0..1; 1 with no pet out
void pet_cmd_search();      // Numpad + : look for drugs around the player; again = stop
void pet_toggle_lethal();  // Numpad - : tackles kill instead of sparing the target
bool pet_lethal();
bool pet_hurt();
void pet_apply_invincible();  // after the menu switched it  // under half its health: the card says so
void pet_toggle_home();  // menu: make the place where the player stands a home, or remove the one here
bool pet_at_home();
void pet_cmd_feed();
void pet_cmd_pet();
void pet_cmd_carry();  // Numpad8 / menu — toggle carry (offset scaled by pet size)
void pet_cmd_roam();   // Numpad9 / menu — wander around where the pet is now

void pet_tick();  // script tick — drives spawn_tick here only

// Global pet op lock: true while Spawning / Dismissing / Cooldown (not Idle or Ready).
bool pet_ops_locked();
// True only in Ready (live pet, post-spawn cooldown may still block dismiss).
bool pet_ops_ready();

PetState& pet_state();
Settings& pet_settings();
bool& pet_dirty();

}  // namespace cp
