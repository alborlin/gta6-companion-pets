#pragma once
#include "cp_types.h"
#include <cstdint>
#include <functional>
#include <vector>

namespace cp {

bool invoker_start();
void invoker_stop();
bool invoker_ready();

uint8_t* game_base();
NativeHandler handler_of(uint64_t id);
bool native_exists(uint64_t id);

// Must run on the elected script tick (inside PLAYER_PED_ID hook).
void native_init(uint64_t id);
void native_push64(uint64_t cell);
uint64_t* native_call();

void push_entity(std::vector<uint64_t>& c, Entity e);
void push_vec3(std::vector<uint64_t>& c, Vector3 v);
void push_bool(std::vector<uint64_t>& c, bool v);
void push_i32(std::vector<uint64_t>& c, int32_t v);
void push_u32(std::vector<uint64_t>& c, uint32_t v);
void push_f32(std::vector<uint64_t>& c, float v);
void push_ptr(std::vector<uint64_t>& c, void* p);

Entity ret_entity(uint64_t* r);
Vector3 ret_vec3(uint64_t* r);
bool ret_bool(uint64_t* r);
float ret_f32(uint64_t* r);
int32_t ret_i32(uint64_t* r);

// Register work that runs each elected script frame.
using TickFn = void (*)();
void register_tick(TickFn fn);

uint64_t script_program();  // current program via TLS scan (for spawn tokens)
uint8_t* game_tls_block();

}  // namespace cp
