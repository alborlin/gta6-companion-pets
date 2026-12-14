#pragma once
#include "cp_types.h"
#include <cstdint>

namespace cp {

// Begin async ped create on the script tick. Poll with spawn_poll until done.
bool spawn_begin(uint64_t model_key, Vector3 pos, float heading);
// Returns: -1 error, 0 pending, 1 done (writes *out).
int spawn_poll(Ped* out);
bool spawn_busy();

}  // namespace cp
