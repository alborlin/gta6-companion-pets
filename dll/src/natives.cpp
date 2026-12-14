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
void delete_ped(Entity& e) {
    if (!e.valid()) return;
    set_mission(e);
    delete_entity(e);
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
void set_rel_group_default(Ped p, uint32_t g) {
    clear();
    push_entity(buf, p);
    push_u32(buf, g);
    native_init(SET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH);
    for (auto c : buf) native_push64(c);
    native_call();
}
uint32_t get_rel_group(Ped p) {
    clear();
    push_entity(buf, p);
    native_init(GET_PED_RELATIONSHIP_GROUP_HASH);
    for (auto c : buf) native_push64(c);
    return static_cast<uint32_t>(ret_i32(native_call()));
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
int32_t get_player_group(int32_t player) {
    clear();
    push_i32(buf, player);
    native_init(GET_PLAYER_GROUP);
    for (auto c : buf) native_push64(c);
    return ret_i32(native_call());
}
void set_ped_as_group_member(Ped p, int32_t group) {
    clear();
    push_entity(buf, p);
    push_i32(buf, group);
    native_init(SET_PED_AS_GROUP_MEMBER);
    for (auto c : buf) native_push64(c);
    native_call();
}
void remove_ped_from_group(Ped p) {
    clear();
    push_entity(buf, p);
    native_init(REMOVE_PED_FROM_GROUP);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_can_attack_friendly(Ped p, bool can, bool p2) {
    clear();
    push_entity(buf, p);
    push_bool(buf, can);
    push_bool(buf, p2);
    native_init(SET_CAN_ATTACK_FRIENDLY);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_ped_can_be_targetted_by_player(Ped p, int32_t player, bool on) {
    clear();
    push_entity(buf, p);
    push_i32(buf, player);
    push_bool(buf, on);
    native_init(SET_PED_CAN_BE_TARGETTED_BY_PLAYER);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_ped_can_be_targetted(Ped p, bool on) {
    clear();
    push_entity(buf, p);
    push_bool(buf, on);
    native_init(SET_PED_CAN_BE_TARGETTED);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool is_ped_in_combat(Ped p, Ped target) {
    clear();
    push_entity(buf, p);
    push_entity(buf, target);
    native_init(IS_PED_IN_COMBAT);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
Entity get_current_target_for_ped(Ped p) {
    clear();
    push_entity(buf, p);
    native_init(GET_CURRENT_TARGET_FOR_PED);
    for (auto c : buf) native_push64(c);
    return ret_entity(native_call());
}
Ped get_melee_target_for_ped(Ped p) {
    clear();
    push_entity(buf, p);
    native_init(GET_MELEE_TARGET_FOR_PED);
    for (auto c : buf) native_push64(c);
    return ret_entity(native_call());
}
bool is_ped_responding_to_threat(Ped p) {
    clear();
    push_entity(buf, p);
    native_init(IS_PED_RESPONDING_TO_THREAT);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
void set_ped_owns_animal(Ped owner, Ped animal, int32_t p2) {
    clear();
    push_entity(buf, owner);
    push_entity(buf, animal);
    push_i32(buf, p2);
    native_init(SET_PED_OWNS_ANIMAL);
    for (auto c : buf) native_push64(c);
    native_call();
}
void clear_ped_combat_group(Ped p) {
    clear();
    push_entity(buf, p);
    native_init(_CLEAR_PED_COMBAT_GROUP);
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
        // Script-common: combatFlags=1, threatResponseFlags=1, duration=-1, p5=0
        push_i32(buf, 1);
        push_i32(buf, 1);
        push_i32(buf, -1);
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

void task_leave_veh(Ped p, Vehicle v, int32_t flags) {
    clear();
    push_entity(buf, p);
    push_entity(buf, v);
    push_i32(buf, flags);
    Ped none{};
    push_entity(buf, none);
    push_u32(buf, 0);
    push_i32(buf, 0);
    native_init(TASK_LEAVE_VEHICLE);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_ped_into_vehicle(Ped p, Vehicle v, int32_t seat) {
    clear();
    push_entity(buf, p);
    push_entity(buf, v);
    push_i32(buf, seat);
    native_init(SET_PED_INTO_VEHICLE);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool is_ped_in_vehicle(Ped p, Vehicle v, bool at_get_in) {
    clear();
    push_entity(buf, p);
    push_entity(buf, v);
    push_bool(buf, false);
    push_bool(buf, false);
    push_bool(buf, at_get_in);
    native_init(IS_PED_IN_VEHICLE);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
bool get_closest_ped(Vector3 pos, float radius, Ped& out) {
    out = {};
    clear();
    push_vec3(buf, pos);
    push_f32(buf, radius);
    push_bool(buf, true);
    push_bool(buf, true);
    push_ptr(buf, &out);
    push_i32(buf, 0);
    push_i32(buf, 0);
    push_i32(buf, 0);
    push_i32(buf, 0);
    native_init(GET_CLOSEST_PED);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call()) && out.valid();
}
bool is_entity_a_ped(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(IS_ENTITY_A_PED);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
int32_t entity_bone_index_by_name(Entity e, uint32_t name_hash) {
    clear();
    push_entity(buf, e);
    push_u32(buf, name_hash);
    native_init(GET_ENTITY_BONE_INDEX_BY_NAME);
    for (auto c : buf) native_push64(c);
    return ret_i32(native_call());
}
void attach_to_entity(Entity child, Entity parent, int32_t bone, Vector3 offset, Vector3 rot, bool soft,
                      bool collision, bool is_ped) {
    clear();
    push_entity(buf, child);
    push_entity(buf, parent);
    push_i32(buf, bone);
    push_vec3(buf, offset);
    push_vec3(buf, rot);
    push_bool(buf, false);  // p9
    push_bool(buf, soft);
    push_bool(buf, collision);
    push_bool(buf, is_ped);
    push_i32(buf, 0);  // vertexIndex
    native_init(ATTACH_ENTITY_TO_ENTITY);
    for (auto c : buf) native_push64(c);
    native_call();
}
void detach_entity(Entity e, bool dynamic, bool collision) {
    clear();
    push_entity(buf, e);
    push_bool(buf, dynamic);
    push_bool(buf, collision);
    native_init(DETACH_ENTITY);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool is_attached(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(IS_ENTITY_ATTACHED);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
void freeze_position(Entity e, bool on) {
    clear();
    push_entity(buf, e);
    push_bool(buf, on);
    native_init(FREEZE_ENTITY_POSITION);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_collision(Entity e, bool enabled, bool keep_physics) {
    clear();
    push_entity(buf, e);
    push_bool(buf, enabled);
    push_bool(buf, true);
    push_bool(buf, keep_physics);
    native_init(SET_ENTITY_COLLISION);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_coords(Entity e, Vector3 pos, bool clear_area) {
    clear();
    push_entity(buf, e);
    push_vec3(buf, pos);
    push_bool(buf, false);
    push_bool(buf, false);
    push_bool(buf, false);
    push_bool(buf, clear_area);
    push_f32(buf, 0.f);
    native_init(SET_ENTITY_COORDS);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_coords_no_offset(Entity e, Vector3 pos) {
    clear();
    push_entity(buf, e);
    push_vec3(buf, pos);
    push_bool(buf, false);
    push_bool(buf, false);
    push_bool(buf, false);
    push_f32(buf, 0.f);
    native_init(SET_ENTITY_COORDS_NO_OFFSET);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_heading(Entity e, float heading) {
    clear();
    push_entity(buf, e);
    push_f32(buf, heading);
    native_init(SET_ENTITY_HEADING);
    for (auto c : buf) native_push64(c);
    native_call();
}
int32_t ped_bone_index(Ped p, int32_t bone_id) {
    clear();
    push_entity(buf, p);
    push_i32(buf, bone_id);
    native_init(GET_PED_BONE_INDEX);
    for (auto c : buf) native_push64(c);
    return ret_i32(native_call());
}
bool get_ground_z(Vector3 coords, float* out_z) {
    if (!out_z) return false;
    float gz = coords.z;
    Vector3 normal{};
    clear();
    push_vec3(buf, coords);
    push_ptr(buf, &gz);
    push_ptr(buf, &normal);
    native_init(GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD);
    for (auto c : buf) native_push64(c);
    bool ok = ret_bool(native_call());
    if (ok) *out_z = gz;
    return ok;
}
bool get_safe_coord(Vector3 coords, bool on_ground, Vector3* out, int32_t flags) {
    if (!out) return false;
    Vector3 pos = coords;
    clear();
    push_vec3(buf, coords);
    push_bool(buf, on_ground);
    push_ptr(buf, &pos);
    push_i32(buf, flags);
    native_init(GET_SAFE_COORD_FOR_PED);
    for (auto c : buf) native_push64(c);
    bool ok = ret_bool(native_call());
    if (ok) *out = pos;
    return ok;
}
void request_anim_dict(int32_t dict_hash) {
    native_init(REQUEST_ANIM_DICT);
    native_push64(static_cast<uint64_t>(static_cast<uint32_t>(dict_hash)));
    native_call();
}
bool has_anim_dict_loaded(int32_t dict_hash) {
    native_init(HAS_ANIM_DICT_LOADED);
    native_push64(static_cast<uint64_t>(static_cast<uint32_t>(dict_hash)));
    return ret_bool(native_call());
}
void remove_anim_dict(int32_t dict_hash) {
    native_init(REMOVE_ANIM_DICT);
    native_push64(static_cast<uint64_t>(static_cast<uint32_t>(dict_hash)));
    native_call();
}
uint32_t joaat(const char* s) {
    uint32_t h = 0;
    if (!s) return 0;
    while (*s) {
        char c = *s++;
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
        h += static_cast<uint8_t>(c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}
uint32_t get_hash_key(const char* s) {
    // Prefer local joaat (Scarlett GET_HASH_KEY takes a script string pointer).
    return joaat(s);
}
void set_can_ragdoll(Ped p, bool on) {
    clear();
    push_entity(buf, p);
    push_bool(buf, on);
    native_init(SET_PED_CAN_RAGDOLL);
    for (auto c : buf) native_push64(c);
    native_call();
}
Vector3 world_pos_of_bone(Entity e, int32_t bone) {
    clear();
    push_entity(buf, e);
    push_i32(buf, bone);
    native_init(GET_WORLD_POSITION_OF_ENTITY_BONE);
    for (auto c : buf) native_push64(c);
    return ret_vec3(native_call());
}
Vector3 offset_from_world(Entity e, Vector3 world) {
    clear();
    push_entity(buf, e);
    push_vec3(buf, world);
    native_init(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS);
    for (auto c : buf) native_push64(c);
    return ret_vec3(native_call());
}
void set_no_collision_entity(Entity a, Entity b, bool this_frame_only) {
    clear();
    push_entity(buf, a);
    push_entity(buf, b);
    push_bool(buf, this_frame_only);
    native_init(SET_ENTITY_NO_COLLISION_ENTITY);
    for (auto c : buf) native_push64(c);
    native_call();
}
void apply_damage_to_ped(Ped victim, float damage, bool armor, Entity source) {
    clear();
    push_entity(buf, victim);
    push_f32(buf, damage);
    push_bool(buf, false);
    push_bool(buf, armor);
    push_i32(buf, 0);  // damage type
    push_entity(buf, source);
    native_init(APPLY_DAMAGE_TO_PED);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_ped_combat_ability(Ped p, int32_t ability) {
    clear();
    push_entity(buf, p);
    push_i32(buf, ability);
    native_init(SET_PED_COMBAT_ABILITY);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_ped_combat_attributes(Ped p, int32_t attr, bool on) {
    clear();
    push_entity(buf, p);
    push_i32(buf, attr);
    push_bool(buf, on);
    native_init(SET_PED_COMBAT_ATTRIBUTES);
    for (auto c : buf) native_push64(c);
    native_call();
}
int32_t get_entity_health(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(GET_ENTITY_HEALTH);
    for (auto c : buf) native_push64(c);
    return ret_i32(native_call());
}
void set_entity_health(Entity e, int32_t health) {
    clear();
    push_entity(buf, e);
    push_i32(buf, health);
    native_init(SET_ENTITY_HEALTH);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_ai_melee_weapon_damage_modifier(float mod) {
    clear();
    push_f32(buf, mod);
    native_init(SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER);
    for (auto c : buf) native_push64(c);
    native_call();
}

Vector3 get_entity_velocity(Entity e, int32_t rel) {
    clear();
    push_entity(buf, e);
    push_i32(buf, rel);
    native_init(GET_ENTITY_VELOCITY);
    for (auto c : buf) native_push64(c);
    return ret_vec3(native_call());
}
void set_entity_velocity(Entity e, Vector3 v) {
    clear();
    push_entity(buf, e);
    push_vec3(buf, v);
    native_init(SET_ENTITY_VELOCITY);
    for (auto c : buf) native_push64(c);
    native_call();
}
float get_entity_speed(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(GET_ENTITY_SPEED);
    for (auto c : buf) native_push64(c);
    return ret_f32(native_call());
}
void apply_force_to_entity(Entity e, int32_t force_type, Vector3 force, Vector3 offset, int32_t bone,
                           bool is_dir_rel, bool ignore_up, bool is_force_rel, bool p8, bool p9) {
    clear();
    push_entity(buf, e);
    push_i32(buf, force_type);
    push_vec3(buf, force);
    push_vec3(buf, offset);
    push_i32(buf, bone);
    push_bool(buf, is_dir_rel);
    push_bool(buf, ignore_up);
    push_bool(buf, is_force_rel);
    push_bool(buf, p8);
    push_bool(buf, p9);
    native_init(APPLY_FORCE_TO_ENTITY);
    for (auto c : buf) native_push64(c);
    native_call();
}
void set_entity_has_gravity(Entity e, bool on) {
    clear();
    push_entity(buf, e);
    push_bool(buf, on);
    native_init(SET_ENTITY_HAS_GRAVITY);
    for (auto c : buf) native_push64(c);
    native_call();
}
void delete_object(Entity& e) {
    if (!e.valid()) return;
    clear();
    push_ptr(buf, &e);
    native_init(DELETE_OBJECT);
    for (auto c : buf) native_push64(c);
    native_call();
    e = {};
}
void set_activate_object_physics_asap(Entity e, bool on) {
    clear();
    push_entity(buf, e);
    push_bool(buf, on);
    native_init(SET_ACTIVATE_OBJECT_PHYSICS_AS_SOON_AS_IT_IS_UNFROZEN);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool place_object_on_ground(Entity e) {
    clear();
    push_entity(buf, e);
    push_bool(buf, false);
    push_bool(buf, false);
    native_init(PLACE_OBJECT_ON_GROUND_PROPERLY);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
bool try_gameplay_cam_coord(Vector3* out) {
    if (!out) return false;
    if (!native_exists(GET_GAMEPLAY_CAM_COORD)) return false;
    native_init(GET_GAMEPLAY_CAM_COORD);
    *out = ret_vec3(native_call());
    return true;
}
bool try_gameplay_cam_rot(Vector3* out) {
    if (!out) return false;
    if (!native_exists(GET_GAMEPLAY_CAM_ROT)) return false;
    // GTA5: GET_GAMEPLAY_CAM_ROT(rotationOrder) — pass 2 (XYZ).
    clear();
    push_i32(buf, 2);
    native_init(GET_GAMEPLAY_CAM_ROT);
    for (auto c : buf) native_push64(c);
    *out = ret_vec3(native_call());
    return true;
}
bool is_weapon_throwable(uint32_t weapon_hash) {
    clear();
    push_u32(buf, weapon_hash);
    native_init(_IS_WEAPON_THROWABLE);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
bool has_ped_got_weapon(Ped p, uint32_t weapon_hash) {
    clear();
    push_entity(buf, p);
    push_u32(buf, weapon_hash);
    push_i32(buf, 0);
    push_bool(buf, false);
    native_init(HAS_PED_GOT_WEAPON);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
uint32_t get_selected_ped_weapon(Ped p) {
    clear();
    push_entity(buf, p);
    native_init(GET_SELECTED_PED_WEAPON);
    for (auto c : buf) native_push64(c);
    return static_cast<uint32_t>(native_call()[0]);
}
bool get_current_ped_weapon(Ped p, uint32_t* out_hash) {
    uint32_t h = 0;
    clear();
    push_entity(buf, p);
    push_ptr(buf, &h);
    push_i32(buf, 0);
    push_bool(buf, false);
    native_init(GET_CURRENT_PED_WEAPON);
    for (auto c : buf) native_push64(c);
    bool ok = ret_bool(native_call());
    if (out_hash) *out_hash = h;
    return ok;
}
void set_current_ped_weapon(Ped p, uint32_t weapon_hash, bool equip_now) {
    clear();
    push_entity(buf, p);
    push_u32(buf, weapon_hash);
    push_bool(buf, equip_now);
    push_i32(buf, 0);
    push_bool(buf, false);
    push_bool(buf, false);
    push_i32(buf, 4);
    native_init(SET_CURRENT_PED_WEAPON);
    for (auto c : buf) native_push64(c);
    native_call();
}
Entity get_current_ped_weapon_entity(Ped p) {
    clear();
    push_entity(buf, p);
    push_i32(buf, 0);
    native_init(GET_CURRENT_PED_WEAPON_ENTITY_INDEX);
    for (auto c : buf) native_push64(c);
    return ret_entity(native_call());
}
void give_weapon_collection_to_ped(Ped p, uint32_t collection, uint32_t reason) {
    clear();
    push_entity(buf, p);
    push_u32(buf, collection);
    push_u32(buf, reason);
    native_init(_GIVE_WEAPON_COLLECTION_TO_PED);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool get_coords_of_projectile_type_within_distance(Ped p, uint32_t weapon_hash, float dist, Vector3* out) {
    if (!out) return false;
    Vector3 pos{};
    clear();
    push_entity(buf, p);
    push_u32(buf, weapon_hash);
    push_f32(buf, dist);
    push_ptr(buf, &pos);
    push_bool(buf, false);
    push_bool(buf, false);
    native_init(GET_COORDS_OF_PROJECTILE_TYPE_WITHIN_DISTANCE);
    for (auto c : buf) native_push64(c);
    bool ok = ret_bool(native_call());
    if (ok) *out = pos;
    return ok;
}
void remove_all_projectiles_of_type(uint32_t weapon_hash, bool explode) {
    clear();
    push_u32(buf, weapon_hash);
    push_bool(buf, explode);
    native_init(REMOVE_ALL_PROJECTILES_OF_TYPE);
    for (auto c : buf) native_push64(c);
    native_call();
}
void task_go_to_coord(Ped p, Vector3 pos, float speed) {
    clear();
    push_entity(buf, p);
    push_vec3(buf, pos);
    push_f32(buf, speed);
    Ped none{};
    push_entity(buf, none);
    push_bool(buf, false);
    push_u32(buf, 0);
    push_f32(buf, 0.f);
    native_init(TASK_GO_TO_COORD_ANY_MEANS);
    for (auto c : buf) native_push64(c);
    native_call();
}

}  // namespace cp::natives
