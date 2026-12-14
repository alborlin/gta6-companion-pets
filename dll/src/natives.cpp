#include "cp_natives.h"

#include <vector>

namespace cp::natives {
namespace {
std::vector<uint64_t> buf;
void clear() { buf.clear(); }
}  // namespace

Ped player_ped() {
    native_init(PLAYER_PED_ID);
    return ret_entity(native_call());
}
int32_t player_index() {
    native_init(GET_PLAYER_INDEX);
    return ret_i32(native_call());
}
bool does_exist(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(DOES_ENTITY_EXIST);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
bool is_dead(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(IS_ENTITY_DEAD);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
Vector3 coords(Entity e) {
    clear();
    push_entity(buf, e);
    push_bool(buf, true);
    native_init(GET_ENTITY_COORDS);
    for (auto c : buf) native_push64(c);
    return ret_vec3(native_call());
}
float heading(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(GET_ENTITY_HEADING);
    for (auto c : buf) native_push64(c);
    return ret_f32(native_call());
}
Vector3 offset_from(Entity e, Vector3 off) {
    clear();
    push_entity(buf, e);
    push_vec3(buf, off);
    native_init(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS);
    for (auto c : buf) native_push64(c);
    return ret_vec3(native_call());
}
void set_mission(Entity e) {
    clear();
    push_entity(buf, e);
    push_bool(buf, true);
    push_bool(buf, true);
    native_init(SET_ENTITY_AS_MISSION_ENTITY);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_invincible(Entity e, bool on) {
    clear();
    push_entity(buf, e);
    push_bool(buf, on);
    native_init(SET_ENTITY_INVINCIBLE);
    for (auto c : buf) native_push64(c);
    native_call();
}
void delete_entity(Entity& e) {
    if (!e.valid()) return;
    clear();
    push_ptr(buf, &e);
    native_init(DELETE_ENTITY);
    for (auto c : buf) native_push64(c);
    native_call();
    e = {};
}
bool in_any_vehicle(Ped p) {
    clear();
    push_entity(buf, p);
    push_bool(buf, false);
    push_bool(buf, false);
    push_bool(buf, false);
    native_init(IS_PED_IN_ANY_VEHICLE);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
Vehicle vehicle_using(Ped p) {
    clear();
    push_entity(buf, p);
    push_bool(buf, false);
    native_init(GET_VEHICLE_PED_IS_USING);
    for (auto c : buf) native_push64(c);
    return ret_entity(native_call());
}
void set_blocking(Ped p, bool on) {
    clear();
    push_entity(buf, p);
    push_bool(buf, on);
    native_init(SET_BLOCKING_OF_NON_TEMPORARY_EVENTS);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_rel_group(Ped p, uint32_t g) {
    clear();
    push_entity(buf, p);
    push_u32(buf, g);
    native_init(SET_PED_RELATIONSHIP_GROUP_HASH);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_rel_between(int32_t rel, uint32_t a, uint32_t b) {
    clear();
    push_i32(buf, rel);
    push_u32(buf, a);
    push_u32(buf, b);
    native_init(SET_RELATIONSHIP_BETWEEN_GROUPS);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_move_rate(Ped p, float r) {
    clear();
    push_entity(buf, p);
    push_f32(buf, r);
    native_init(SET_PED_MOVE_RATE_OVERRIDE);
    for (auto c : buf) native_push64(c);
    native_call();
}
void clear_tasks(Ped p, bool immediate) {
    clear();
    push_entity(buf, p);
    push_bool(buf, true);
    push_bool(buf, true);
    native_init(immediate ? CLEAR_PED_TASKS_IMMEDIATELY : CLEAR_PED_TASKS);
    for (auto c : buf) native_push64(c);
    native_call();
}
void task_follow(Ped p, Entity t) {
    clear();
    push_entity(buf, p);
    push_entity(buf, t);
    push_vec3(buf, Vector3::make(-0.6f, -1.8f, 0.f));
    push_f32(buf, 2.f);
    push_i32(buf, -1);
    push_f32(buf, 1.5f);
    push_bool(buf, true);
    push_bool(buf, false);
    push_bool(buf, false);
    push_bool(buf, false);
    push_bool(buf, false);
    native_init(TASK_FOLLOW_TO_OFFSET_OF_ENTITY);
    for (auto c : buf) native_push64(c);
    native_call();
}
void task_go_to(Ped p, Entity t) {
    clear();
    push_entity(buf, p);
    push_entity(buf, t);
    push_i32(buf, -1);
    push_f32(buf, 1.5f);
    push_f32(buf, 2.f);
    native_init(TASK_GO_TO_ENTITY);
    for (auto c : buf) native_push64(c);
    native_call();
}
void task_stand(Ped p, int32_t ms) {
    clear();
    push_entity(buf, p);
    push_i32(buf, ms);
    native_init(TASK_STAND_STILL);
    for (auto c : buf) native_push64(c);
    native_call();
}
void task_combat(Ped p, Entity t, bool animal) {
    clear();
    push_entity(buf, p);
    push_entity(buf, t);
    if (animal) {
        push_i32(buf, 0);
        push_bool(buf, true);
        native_init(TASK_COMBAT_ANIMAL_CHARGE_PED);
    } else {
        push_u32(buf, 0);
        push_i32(buf, 0);
        push_i32(buf, 0);
        push_i32(buf, 0);
        native_init(TASK_COMBAT_PED);
    }
    for (auto c : buf) native_push64(c);
    native_call();
}
void task_enter_veh(Ped p, Vehicle v, int32_t seat) {
    clear();
    push_entity(buf, p);
    push_entity(buf, v);
    push_i32(buf, -1);
    push_i32(buf, seat);
    push_f32(buf, 2.f);
    push_i32(buf, 1);
    native_init(TASK_ENTER_VEHICLE);
    for (auto c : buf) native_push64(c);
    native_call();
}
void task_leave_any(Ped p) {
    clear();
    push_entity(buf, p);
    push_i32(buf, 0);
    push_i32(buf, 0);
    native_init(TASK_LEAVE_ANY_VEHICLE);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool seat_free(Vehicle v, int32_t seat) {
    clear();
    push_entity(buf, v);
    push_i32(buf, seat);
    native_init(IS_VEHICLE_SEAT_FREE);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
bool free_aiming(int32_t player) {
    clear();
    push_i32(buf, player);
    native_init(IS_PLAYER_FREE_AIMING);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
bool free_aim_target(int32_t player, Entity& out) {
    out = {};
    clear();
    push_i32(buf, player);
    push_ptr(buf, &out);
    native_init(GET_ENTITY_PLAYER_IS_FREE_AIMING_AT);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call()) && out.valid();
}
bool player_target(int32_t player, Entity& out) {
    out = {};
    clear();
    push_i32(buf, player);
    push_ptr(buf, &out);
    native_init(GET_PLAYER_TARGET_ENTITY);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call()) && out.valid();
}
int32_t blip_add(Entity e) {
    clear();
    push_u32(buf, 0);
    push_entity(buf, e);
    push_u32(buf, 0);
    push_i32(buf, 0);
    push_vec3(buf, {});
    push_bool(buf, false);
    native_init(BLIP_ADD_FOR_ENTITY);
    for (auto c : buf) native_push64(c);
    return ret_i32(native_call());
}
void blip_remove(int32_t& blip) {
    if (!blip) return;
    clear();
    push_ptr(buf, &blip);
    native_init(REMOVE_BLIP);
    for (auto c : buf) native_push64(c);
    native_call();
    blip = 0;
}

bool is_model_valid(uint64_t model) {
    native_init(IS_MODEL_VALID);
    native_push64(model);
    return ret_bool(native_call());
}
bool is_model_in_cdimage(uint64_t model) {
    native_init(IS_MODEL_IN_CDIMAGE);
    native_push64(model);
    return ret_bool(native_call());
}
bool has_model_loaded(uint64_t model) {
    native_init(HAS_MODEL_LOADED);
    native_push64(model);
    return ret_bool(native_call());
}
void request_model(uint64_t model) {
    native_init(REQUEST_MODEL);
    native_push64(model);
    native_push64(0);
    native_call();
}
void set_model_no_longer_needed(uint64_t model) {
    native_init(SET_MODEL_AS_NO_LONGER_NEEDED);
    native_push64(model);
    native_call();
}

void set_entity_visible(Entity e, bool on) {
    clear();
    push_entity(buf, e);
    push_bool(buf, on);
    native_init(SET_ENTITY_VISIBLE);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool is_entity_visible(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(IS_ENTITY_VISIBLE);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
bool is_entity_visible_to_script(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(IS_ENTITY_VISIBLE_TO_SCRIPT);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
bool is_entity_on_screen(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(IS_ENTITY_ON_SCREEN);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
int32_t get_entity_alpha(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(GET_ENTITY_ALPHA);
    for (auto c : buf) native_push64(c);
    return ret_i32(native_call());
}
void reset_entity_alpha(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(RESET_ENTITY_ALPHA);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_entity_alpha(Entity e, int32_t alpha, bool skin) {
    clear();
    push_entity(buf, e);
    push_i32(buf, alpha);
    push_bool(buf, skin);
    native_init(SET_ENTITY_ALPHA);
    for (auto c : buf) native_push64(c);
    native_call();
}
uint64_t get_entity_model(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(GET_ENTITY_MODEL);
    for (auto c : buf) native_push64(c);
    return native_call()[0];
}
bool is_ped_ready_to_render(Ped p) {
    clear();
    push_entity(buf, p);
    native_init(IS_PED_READY_TO_RENDER);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
uint32_t get_number_of_streaming_requests() {
    native_init(GET_NUMBER_OF_STREAMING_REQUESTS);
    return static_cast<uint32_t>(native_call()[0]);
}
void request_collision_at_coord(Vector3 pos) {
    clear();
    push_vec3(buf, pos);
    native_init(REQUEST_COLLISION_AT_COORD);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool try_set_ped_default_component_variation(Ped p) {
    // Candidate hash — caller should SEH-wrap; returns true if call returned.
    clear();
    push_entity(buf, p);
    native_init(SET_PED_DEFAULT_COMPONENT_VARIATION);
    for (auto c : buf) native_push64(c);
    native_call();
    return true;
}
bool try_set_ped_random_component_variation(Ped p, int32_t p1) {
    clear();
    push_entity(buf, p);
    push_i32(buf, p1);
    native_init(SET_PED_RANDOM_COMPONENT_VARIATION);
    for (auto c : buf) native_push64(c);
    native_call();
    return true;
}

}  // namespace cp::natives
