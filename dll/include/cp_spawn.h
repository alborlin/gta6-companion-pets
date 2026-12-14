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

bool spawn_busy();
void spawn_cancel();

// Separate object create path (does not share the ped spawn job).
bool object_spawn_request(uint64_t model_key, Vector3 pos, const char* label = nullptr);
int object_spawn_tick(Entity* out);  // -1 / 0 / 1
bool object_spawn_busy();
void object_spawn_cancel();

}  // namespace cp
