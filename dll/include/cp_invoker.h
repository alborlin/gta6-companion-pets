#pragma once
#include "cp_config.h"
#include "cp_types.h"
#include <cstdint>
#include <vector>

namespace cp {

// Start worker: waits for boot delay + larp-image (or layer) module, then
// optionally hooks. Safe mode only probes. Call from worker thread only.
bool invoker_start(const Config& cfg);
void invoker_stop();
bool invoker_ready();
bool invoker_stood_down();

uint8_t* game_base();
NativeHandler handler_of(uint64_t id);
bool native_exists(uint64_t id);

void native_init(uint64_t id);
void native_push64(uint64_t cell);
uint64_t* native_call();
// Outcome of the last native_call: 0 = handler ran cleanly; an exception code if it faulted;
// kNativeSkipped if it never ran (unknown id, wrong thread, stood down / disabled).
inline constexpr uint32_t kNativeSkipped = 0xFFFFFFFFu;
uint32_t native_last_fault();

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

using TickFn = void (*)();
void register_tick(TickFn fn);

uint64_t script_program();
uint8_t* game_tls_block();

}  // namespace cp
