#include "cp_natives.h"
#include "cp_log.h"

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
bool in_game() {
    native_init(GET_IS_LOADING_SCREEN_ACTIVE);
    if (ret_bool(native_call())) return false;
    native_init(IS_SCREEN_FADED_IN);
    return ret_bool(native_call());
}
void set_damage_from_group(Entity e, bool can, uint32_t group) {
    clear();
    push_entity(buf, e);
    push_bool(buf, can);
    push_u32(buf, group);
    native_init(SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool damaged_by(Entity e, Entity by) {
    clear();
    push_entity(buf, e);
    push_entity(buf, by);
    push_bool(buf, true);
    push_bool(buf, true);
    native_init(HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
bool objects_near(Vector3 at, float radius, std::vector<Entity>& out) {
    out.clear();
    clear();
    push_u32(buf, 0xE63A0D71u);  // joaat("volsphere"); it takes only that, volbox and volcylinder
    push_vec3(buf, at);
    push_vec3(buf, Vector3::make(0.f, 0.f, 0.f));
    push_vec3(buf, Vector3::make(radius, radius, radius));
    native_init(0xE5062379AFDFDD05ull);  // _CREATE_VOLUME_BY_HASH
    for (auto c : buf) native_push64(c);
    const uint64_t vol = static_cast<uint32_t>(native_call()[0]);
    if (native_last_fault() || !vol || vol == 0xFFFFFFFFu) return false;
    native_init(0xCCDFF9A55E50E9F7ull);  // CREATE_ITEMSET
    native_push64(1);
    const uint64_t set = static_cast<uint32_t>(native_call()[0]);
    if (set) {
        native_init(0xD0BFF476779E8E5Eull);  // _GET_ENTITIES_IN_VOLUME(volume, itemset, 3 = objects)
        for (uint64_t v : {vol, set, uint64_t{3}}) native_push64(v);
        const int n = native_last_fault() ? 0 : static_cast<int>(native_call()[0]);
        for (int i = 0; i < n && i < 256 && !native_last_fault(); ++i) {
            native_init(0xF05489EDD8A5D1D3ull);  // GET_INDEXED_ITEM_IN_ITEMSET(index, itemset)
            native_push64(static_cast<uint64_t>(i));
            native_push64(set);
            const uint64_t item = static_cast<uint32_t>(native_call()[0]);
            if (!item) continue;
            native_init(0x2B1050F111FB3F50ull);  // _GET_ENTITY_FROM_ITEM
            native_push64(item);
            const Entity e = ret_entity(native_call());
            if (e.valid()) out.push_back(e);
        }
        native_init(0xEFAB646D8ED43960ull);  // DESTROY_ITEMSET
        native_push64(set);
        native_call();
    }
    native_init(0xA3B9C5ACBC079810ull);  // DELETE_VOLUME
    native_push64(vol);
    native_call();
    return true;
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
// Both target natives: never on a ped without running AI, and never again after one fault (see ped_simulated).
static bool g_target_natives_off = false;
static Entity target_native(uint64_t native, Ped p) {
    if (g_target_natives_off || !ped_simulated(p)) return {};
    clear();
    push_entity(buf, p);
    native_init(native);
    for (auto c : buf) native_push64(c);
    Entity e = ret_entity(native_call());
    if (native_last_fault() != 0) {
        g_target_natives_off = true;
        return {};
    }
    return e;
}
Entity get_current_target_for_ped(Ped p) {
    return target_native(GET_CURRENT_TARGET_FOR_PED, p);
}
Ped get_melee_target_for_ped(Ped p) {
    return target_native(GET_MELEE_TARGET_FOR_PED, p);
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
void task_go_to_entity(Ped p, Entity t, float stop_at, float speed) {
    clear();
    push_entity(buf, p);
    push_entity(buf, t);
    push_i32(buf, -1);
    push_f32(buf, stop_at);
    push_f32(buf, speed);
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
void task_wander_in_area(Ped p, Vector3 center, float radius, float min_len, float wait_s) {
    clear();
    push_entity(buf, p);
    push_vec3(buf, center);
    push_f32(buf, radius);
    push_f32(buf, min_len);
    push_f32(buf, wait_s);
    push_bool(buf, false);
    native_init(TASK_WANDER_IN_AREA);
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
void task_knocked_out(Ped p, bool permanently) {
    clear();
    push_entity(buf, p);
    push_i32(buf, 0);  // duration; type unsure (int vs float) so we rely on "permanently" + CLEAR_PED_TASKS
    push_bool(buf, permanently);
    native_init(TASK_KNOCKED_OUT);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool is_ragdoll(Ped p) {
    clear();
    push_entity(buf, p);
    native_init(IS_PED_RAGDOLL);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
uint64_t call_entity_raw(uint64_t native, Entity e) {
    clear();
    push_entity(buf, e);
    native_init(native);
    for (auto c : buf) native_push64(c);
    return native_call()[0];
}
Entity call_entity_entity(uint64_t native, Entity e) {
    clear();
    push_entity(buf, e);
    native_init(native);
    for (auto c : buf) native_push64(c);
    return ret_entity(native_call());
}
std::vector<Entity> nearby_peds(Ped p) {
    static bool off = false;
    std::vector<Entity> v;
    if (off || !does_exist(p)) return v;
    uint64_t list = 0;
    clear();
    push_entity(buf, p);
    push_ptr(buf, &list);
    push_i32(buf, -1);  // ped type to leave out: none
    native_init(GET_PED_NEARBY_PEDS);
    for (auto c : buf) native_push64(c);
    native_call();
    if (native_last_fault() != 0 || !list) {
        off = native_last_fault() != 0;
        return v;
    }
    // Copied before any other native runs: the list belongs to the script engine's garbage collector.
    const uint8_t* o = reinterpret_cast<const uint8_t*>(list);
    uint32_t count = 0, capacity = 0, stride = 0;
    memcpy(&count, o + 0x08, 4);
    memcpy(&capacity, o + 0x0c, 4);
    memcpy(&stride, o + 0x10, 4);
    if (stride != sizeof(Entity) || count > capacity || capacity > 4096) {
        off = true;  // not the layout we know
        logf("natives: nearby list has an unknown layout (count=%u capacity=%u stride=%u) - not used", count, capacity,
             stride);
        return v;
    }
    v.resize(count);
    if (count) memcpy(v.data(), o + 0x28, count * sizeof(Entity));
    return v;
}
uint32_t relationship(Ped a, Ped b, bool* ok) {
    clear();
    push_entity(buf, a);
    push_entity(buf, b);
    native_init(GET_RELATIONSHIP_BETWEEN_PEDS);
    for (auto c : buf) native_push64(c);
    const uint32_t r = (uint32_t)native_call()[0];
    *ok = native_last_fault() == 0;
    return r;
}
bool screen_pos(Vector3 at, float* x, float* y) {
    uint64_t sx = 0, sy = 0;
    clear();
    push_vec3(buf, at);
    push_ptr(buf, &sx);
    push_ptr(buf, &sy);
    native_init(GET_SCREEN_COORD_FROM_WORLD_COORD);
    for (auto c : buf) native_push64(c);
    if (!ret_bool(native_call()) || native_last_fault() != 0) return false;
    memcpy(x, &sx, 4);
    memcpy(y, &sy, 4);
    return *x > 0.f && *x < 1.f && *y > 0.f && *y < 1.f;
}
bool entity_int_bool(uint64_t native, Entity e, int32_t i) {
    clear();
    push_entity(buf, e);
    push_i32(buf, i);
    native_init(native);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
bool is_task_active(Ped p, int32_t task) { return entity_int_bool(GET_IS_TASK_ACTIVE, p, task); }
int32_t get_entity_max_health(Entity e) {
    clear();
    push_entity(buf, e);
    push_bool(buf, false);
    native_init(GET_ENTITY_MAX_HEALTH);
    for (auto c : buf) native_push64(c);
    return ret_i32(native_call());
}
bool task_grapple(Ped p, Ped target) {
    static bool off = false;
    if (off || !does_exist(p) || !does_exist(target) || !ped_simulated(p) || !ped_simulated(target)) return false;
    alignas(16) static uint8_t block[0x100];  // far more than the 0x44 bytes the game reads
    memset(block, 0, sizeof(block));
    memcpy(block + 0x00, &p, sizeof(p));
    memcpy(block + 0x10, &target, sizeof(target));
    clear();
    push_ptr(buf, block);
    native_init(TASK_GRAPPLE);
    for (auto c : buf) native_push64(c);
    native_call();
    off = native_last_fault() != 0;
    return !off;
}
void start_scenario(Ped p, uint32_t scenario) {
    clear();
    push_entity(buf, p);
    push_u32(buf, scenario);
    push_i32(buf, -1);     // until told otherwise
    push_bool(buf, true);  // with the enter animation
    push_u32(buf, 0);      // conditional animation: the game picks
    push_f32(buf, -1.f);   // heading: as it is
    push_bool(buf, false);
    native_init(TASK_START_SCENARIO_IN_PLACE_HASH);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool using_scenario(Ped p, uint32_t scenario) {
    clear();
    push_entity(buf, p);
    push_u32(buf, scenario);
    native_init(IS_PED_USING_SCENARIO_HASH);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
uint32_t equipped_look(Ped p) { return static_cast<uint32_t>(call_entity_raw(GET_EQUIPPED_OUTFIT_FOR_PED, p)); }
bool weapon_valid(uint32_t weapon) {
    native_init(IS_WEAPON_VALID);
    native_push64(weapon);
    return ret_bool(native_call());
}
bool has_weapon(Ped p, uint32_t weapon) {
    native_init(HAS_PED_GOT_WEAPON);
    for (uint64_t c : {p.a, p.b, uint64_t{weapon}, uint64_t{0xFFFFFFFF}, uint64_t{0}}) native_push64(c);
    return ret_bool(native_call());
}
void equip_weapon(Ped p, uint32_t weapon) {
    native_init(SET_CURRENT_PED_WEAPON);
    for (uint64_t c : {p.a, p.b, uint64_t{weapon}, uint64_t{1}, uint64_t{0}, uint64_t{0}, uint64_t{0}, uint64_t{4}})
        native_push64(c);
    native_call();
}
void set_leg_ik(Ped p, int32_t mode) {
    clear();
    push_entity(buf, p);
    push_i32(buf, mode);
    native_init(SET_PED_LEG_IK_MODE);
    for (auto c : buf) native_push64(c);
    native_call();
}
Entity create_scenario_point_on(Entity on, uint32_t scenario, Vector3 at, float heading) {
    clear();
    push_entity(buf, on);
    push_entity(buf, Entity{});  // any free id
    push_u32(buf, scenario);
    push_vec3(buf, at);
    push_f32(buf, heading);
    push_i32(buf, 0);      // not read
    push_f32(buf, 0.f);    // radius: the scenario's own
    push_bool(buf, true);
    native_init(CREATE_SCENARIO_POINT_HASH_ATTACHED_TO_ENTITY);
    for (auto c : buf) native_push64(c);
    Entity e = ret_entity(native_call());
    return native_last_fault() == 0 ? e : Entity{};
}
bool scenario_point_exists(Entity point) { return (call_entity_raw(DOES_SCENARIO_POINT_EXIST, point) & 0xff) != 0; }
Vector3 scenario_point_coords(Entity point) {
    clear();
    push_entity(buf, point);
    push_bool(buf, true);  // in the world, not in the space of what it is attached to
    native_init(GET_SCENARIO_POINT_COORDS);
    for (auto c : buf) native_push64(c);
    return ret_vec3(native_call());
}
void delete_scenario_point(Entity point) {
    clear();
    push_ptr(buf, &point);
    native_init(DELETE_SCENARIO_POINT);
    for (auto c : buf) native_push64(c);
    native_call();
}
void use_scenario_point(Ped p, Entity point) {
    clear();
    push_entity(buf, p);
    push_entity(buf, point);
    push_u32(buf, 0);       // conditional animation: the game picks
    push_i32(buf, -1);      // until told otherwise
    push_bool(buf, true);
    push_bool(buf, true);   // be there at once
    push_u32(buf, 0);
    push_bool(buf, false);
    push_f32(buf, -1.f);
    push_bool(buf, false);
    push_bool(buf, false);
    native_init(TASK_USE_SCENARIO_POINT);
    for (auto c : buf) native_push64(c);
    native_call();
}
bool leave_scenario_to(Ped p, Vector3 towards) {
    clear();
    push_entity(buf, p);
    push_vec3(buf, towards);
    push_i32(buf, 0);
    native_init(SET_PED_SHOULD_PLAY_QUICK_SCENARIO_EXIT);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
void leave_scenario(Ped p) { call_entity_raw(SET_PED_SHOULD_PLAY_NORMAL_SCENARIO_EXIT, p); }
float camera_heading() {
    native_init(GET_GAMEPLAY_CAM_ROT);
    native_push64(2);  // the usual rotation order
    const Vector3 r = ret_vec3(native_call());
    return native_last_fault() == 0 ? r.z : heading(player_ped());
}
void task_bark(Ped p, Entity at) {
    clear();
    push_entity(buf, p);
    push_entity(buf, at);
    push_bool(buf, false);
    native_init(TASK_BARK);
    for (auto c : buf) native_push64(c);
    native_call();
}
void stop_speaking(Ped p, bool stop) {
    clear();
    push_entity(buf, p);
    push_bool(buf, stop);
    native_init(0xAADF1C2C629B28BFull);  // STOP_PED_SPEAKING
    for (auto c : buf) native_push64(c);
    native_call();
}
bool speech_playing(Ped p) {
    clear();
    push_entity(buf, p);
    native_init(0xA05C61368D6F8DCAull);  // IS_ANY_SPEECH_PLAYING
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
void stop_speech(Ped p) {
    for (uint64_t id : {0x907E26F2862D0F19ull, 0x90F124F047413F35ull}) {  // STOP_CURRENT_PLAYING_(AMBIENT_)SPEECH
        clear();
        push_entity(buf, p);
        push_u32(buf, 0);
        native_init(id);
        for (auto c : buf) native_push64(c);
        native_call();
    }
}
uint32_t last_speech(Ped p) {
    clear();
    push_entity(buf, p);
    native_init(0x897996699400483Dull);  // _GET_LAST_PLAYED_SPEECH_FOR_PED
    for (auto c : buf) native_push64(c);
    return static_cast<uint32_t>(ret_i32(native_call()));
}
void task_turn_to(Ped p, Entity at, int32_t ms) {
    clear();
    push_entity(buf, p);
    push_entity(buf, at);
    push_i32(buf, ms);
    push_f32(buf, -1.f);
    push_f32(buf, -1.f);
    push_f32(buf, -1.f);
    native_init(TASK_TURN_PED_TO_FACE_ENTITY);
    for (auto c : buf) native_push64(c);
    native_call();
}
uint32_t held_weapon(Ped p) { return static_cast<uint32_t>(call_entity_raw(GET_PED_CURRENT_HELD_WEAPON, p)); }
Entity held_weapon_entity(Ped p) {
    clear();
    push_entity(buf, p);
    push_i32(buf, 0);  // attach point: the main hand
    native_init(GET_CURRENT_PED_WEAPON_ENTITY_INDEX);
    for (auto c : buf) native_push64(c);
    return ret_entity(native_call());
}
uint32_t weapon_group(uint32_t weapon) {
    native_init(GET_WEAPONTYPE_GROUP);
    native_push64(weapon);
    return static_cast<uint32_t>(ret_i32(native_call()));
}
Entity closest_object(Vector3 at, float radius, uint64_t model) {
    clear();
    push_vec3(buf, at);
    push_f32(buf, radius);
    native_init(GET_CLOSEST_OBJECT_OF_TYPE);
    for (auto c : buf) native_push64(c);
    for (uint64_t c : {model, uint64_t{0}, uint64_t{0}, uint64_t{1}}) native_push64(c);
    return ret_entity(native_call());
}
Vector3 forward_vector(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(GET_ENTITY_FORWARD_VECTOR);
    for (auto c : buf) native_push64(c);
    return ret_vec3(native_call());
}
void task_go_to_coord(Ped p, Vector3 at, float speed) {
    clear();
    push_entity(buf, p);
    push_vec3(buf, at);
    push_f32(buf, speed);
    push_entity(buf, Entity{});  // no vehicle
    push_bool(buf, false);
    push_i32(buf, 0);
    push_f32(buf, -1.f);
    native_init(TASK_GO_TO_COORD_ANY_MEANS);
    for (auto c : buf) native_push64(c);
    native_call();
}
int32_t interior_of(Entity e) {
    clear();
    push_entity(buf, e);
    native_init(0xA89B909E4BE89767ull);  // GET_INTERIOR_FROM_ENTITY
    for (auto c : buf) native_push64(c);
    return ret_i32(native_call());
}
bool is_boat(Vehicle v) {
    const uint64_t model = get_entity_model(v);
    native_init(IS_THIS_MODEL_A_BOAT);
    native_push64(model);
    return ret_bool(native_call());
}
bool is_on_vehicle(Ped p) {
    clear();
    push_entity(buf, p);
    push_bool(buf, false);
    native_init(IS_PED_ON_VEHICLE);
    for (auto c : buf) native_push64(c);
    return ret_bool(native_call());
}
bool ped_simulated(Ped p) {
    for (int32_t i = 0; i < 600; ++i) {
        if (is_task_active(p, i)) return true;  // usually found early
        if (native_last_fault() != 0) return false;
    }
    return false;
}
bool free_aiming_at(int32_t player, Entity e) {
    clear();
    push_i32(buf, player);
    push_entity(buf, e);
    native_init(IS_PLAYER_FREE_AIMING_AT_ENTITY);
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
    // VI signature (nativedb 1794606036): entity, int damage, int, entity source, bool, uint.
    // Damage is an int: pushing float bits read as ~1e9 and killed on the first tick.
    int32_t dmg = static_cast<int32_t>(damage + 0.5f);
    if (dmg < 1) dmg = 1;
    push_entity(buf, victim);
    push_i32(buf, dmg);
    push_i32(buf, armor ? 1 : 0);
    push_entity(buf, source);
    push_bool(buf, false);
    push_i32(buf, 0);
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
    // VI signature: entity, int health, entity source, bool, bool (7 cells).
    push_entity(buf, e);
    push_i32(buf, health);
    push_entity(buf, Entity{});
    push_bool(buf, false);
    push_bool(buf, false);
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

}  // namespace cp::natives
