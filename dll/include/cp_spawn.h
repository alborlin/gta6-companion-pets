#pragma once
#include "cp_types.h"
#include <cstdint>

namespace cp {

enum class SpawnKind { Pet, HumanTest };

// Queue a spawn request. Actual REQUEST_MODEL / async create / poll run only
// from spawn_tick() on the elected script thread (not the overlay thread).
bool spawn_request(uint64_t model_key, Vector3 pos, float heading, SpawnKind kind = SpawnKind::Pet,
                   const char* label = nullptr);

// Drive the state machine one script frame. Returns: -1 error, 0 pending/idle, 1 done (*out set).
int spawn_tick(Ped* out);

// Put a weapon or a throwable toy in a ped's hand. The game hands it over some frames later: give_weapon_tick() waits
// for that and equips it. Script thread only.
bool give_weapon(Ped ped, uint32_t weapon);
void give_weapon_tick();

// Dress a ped in one of its model's looks. The game loads it first; look_tick() puts it on when it is there.
bool wear_look(Ped ped, uint32_t look);
void look_tick();
bool look_busy();

bool spawn_busy();
void spawn_cancel();

// Live-ped pin: CREATE_PED pin is kept until dismiss. Call spawn_unpin_live() before DELETE_PED.
bool spawn_live_pinned();
uint32_t spawn_live_pin_handle();
void spawn_unpin_live();

}  // namespace cp
