#pragma once
#include <vector>
#include "cp_invoker.h"
#include "cp_types.h"

namespace cp::natives {

inline constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77ull;
inline constexpr uint64_t GET_PLAYER_INDEX = 0x26A8372BB81C7A4Full;
inline constexpr uint64_t GET_FRAME_COUNT = 0x030EFF3E882056A7ull;
inline constexpr uint64_t IS_PLAYER_FREE_AIMING = 0xB41E31626C906982ull;
inline constexpr uint64_t IS_PLAYER_FREE_AIMING_AT_ENTITY = 0x978EC2DA73983EE3ull;
inline constexpr uint64_t TASK_KNOCKED_OUT = 0xF5B6A5D706FBD80Full;
inline constexpr uint64_t IS_PED_RAGDOLL = 0xA7E3A4AAB81B1688ull;
inline constexpr uint64_t GET_ENTITY_PLAYER_IS_FREE_AIMING_AT = 0xF47CF152597E83EEull;
inline constexpr uint64_t GET_PLAYER_TARGET_ENTITY = 0x6637598F5199C222ull;
inline constexpr uint64_t DOES_ENTITY_EXIST = 0xD1F0E9882BD42914ull;
inline constexpr uint64_t GET_ENTITY_COORDS = 0x6C660BB25792A0F9ull;
inline constexpr uint64_t GET_ENTITY_HEADING = 0x91D0AAF83DCF226Aull;
inline constexpr uint64_t SET_ENTITY_AS_MISSION_ENTITY = 0xF7D1A79123E63D77ull;
inline constexpr uint64_t SET_ENTITY_INVINCIBLE = 0x3BD903475A3C78C9ull;
inline constexpr uint64_t DELETE_ENTITY = 0x42E65B68B32C7387ull;
inline constexpr uint64_t IS_ENTITY_DEAD = 0x18AFB44582A4E077ull;
inline constexpr uint64_t GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS = 0x4F1ED7B7E7660CD7ull;
inline constexpr uint64_t IS_PED_IN_ANY_VEHICLE = 0xE2DA35F466854298ull;
inline constexpr uint64_t GET_VEHICLE_PED_IS_USING = 0xE5D157829F6B52FEull;
inline constexpr uint64_t SET_BLOCKING_OF_NON_TEMPORARY_EVENTS = 0x9268240B607556B2ull;
inline constexpr uint64_t SET_PED_RELATIONSHIP_GROUP_HASH = 0x7D62226D37F58B53ull;
inline constexpr uint64_t SET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH = 0xAE786617524C0DF9ull;
inline constexpr uint64_t SET_RELATIONSHIP_BETWEEN_GROUPS = 0xC8A5C85240DA1476ull;
inline constexpr uint64_t GET_PED_RELATIONSHIP_GROUP_HASH = 0x9D26A0FB82422FB7ull;
inline constexpr uint64_t GET_PLAYER_GROUP = 0xCF9B81F4F8A39054ull;
inline constexpr uint64_t SET_PED_AS_GROUP_MEMBER = 0x9A24CE4A60CB7F01ull;
inline constexpr uint64_t REMOVE_PED_FROM_GROUP = 0x04EB943D128BFF80ull;
inline constexpr uint64_t SET_CAN_ATTACK_FRIENDLY = 0x600638A24C4E34CBull;  // VI = ~swap GTA5
inline constexpr uint64_t SET_PED_CAN_BE_TARGETTED_BY_PLAYER = 0x1F7C9589994A848Dull;
inline constexpr uint64_t SET_PED_CAN_BE_TARGETTED = 0x7FAEC5529C0A7083ull;
inline constexpr uint64_t IS_PED_IN_COMBAT = 0x9959D871B7A60E03ull;
inline constexpr uint64_t GET_CURRENT_TARGET_FOR_PED = 0x6BFF5F4A3299015Dull;
inline constexpr uint64_t GET_MELEE_TARGET_FOR_PED = 0xED6802C6E75C1611ull;
inline constexpr uint64_t IS_PED_RESPONDING_TO_THREAT = 0xBCC0D32988ADA440ull;
inline constexpr uint64_t SET_PED_OWNS_ANIMAL = 0xACC25696A15377DCull;
inline constexpr uint64_t _CLEAR_PED_COMBAT_GROUP = 0x879D40B162C2AFA6ull;
inline constexpr uint64_t SET_PED_MOVE_RATE_OVERRIDE = 0x5AF5C62EF7A407F0ull;
inline constexpr uint64_t CLEAR_PED_TASKS = 0xE9500D321E10C3EDull;
inline constexpr uint64_t CLEAR_PED_TASKS_IMMEDIATELY = 0x834CDF67555CB075ull;
inline constexpr uint64_t TASK_FOLLOW_TO_OFFSET_OF_ENTITY = 0xCA847381CFB51BD1ull;
inline constexpr uint64_t TASK_GO_TO_ENTITY = 0x14F2E77D95F8EDBAull;
inline constexpr uint64_t TASK_STAND_STILL = 0x126CE6A66E641EC1ull;
// scripthook-vi nativedb 1794606036 (Scarlett 1.0.2.1), corroborated: entity, vector3, float x3, bool (8 cells)
inline constexpr uint64_t TASK_WANDER_IN_AREA = 0x5C5F0CEA1FABCB93ull;
inline constexpr uint64_t TASK_COMBAT_PED = 0xF8453B7B0E991B7Bull;
inline constexpr uint64_t TASK_COMBAT_ANIMAL_CHARGE_PED = 0x30660C9711C55BEBull;
inline constexpr uint64_t TASK_ENTER_VEHICLE = 0xB92F63573DF1AF55ull;
inline constexpr uint64_t TASK_LEAVE_ANY_VEHICLE = 0xC090DDB8AFB2AB20ull;
inline constexpr uint64_t TASK_LEAVE_VEHICLE = 0x5B6F41FD2C24319Eull;
inline constexpr uint64_t SET_PED_INTO_VEHICLE = 0x61E3F9C208A4F29Dull;
inline constexpr uint64_t IS_VEHICLE_SEAT_FREE = 0x355B131B1FAD3E4Eull;
inline constexpr uint64_t IS_PED_IN_VEHICLE = 0xD86446245C11B5F8ull;
inline constexpr uint64_t GET_CLOSEST_PED = 0x58807E9B3CC54789ull;
inline constexpr uint64_t IS_ENTITY_A_PED = 0xD225B15A307E896Eull;
inline constexpr uint64_t GET_ENTITY_BONE_INDEX_BY_NAME = 0x3893EDB145357016ull;
inline constexpr uint64_t ATTACH_ENTITY_TO_ENTITY = 0x54F86920946442C7ull;
inline constexpr uint64_t DETACH_ENTITY = 0x4071352C9B321629ull;
inline constexpr uint64_t IS_ENTITY_ATTACHED = 0x40A63F48119529C5ull;
inline constexpr uint64_t FREEZE_ENTITY_POSITION = 0x294E68AB82610485ull;
inline constexpr uint64_t SET_ENTITY_COLLISION = 0xF6BAC47309907DF6ull;
inline constexpr uint64_t SET_ENTITY_COORDS = 0xF9F5FD94F97BC258ull;
inline constexpr uint64_t SET_ENTITY_COORDS_NO_OFFSET = 0x53E25C7ADC65CCAEull;
inline constexpr uint64_t SET_ENTITY_HEADING = 0xBA3B9AE430D463F9ull;
inline constexpr uint64_t GET_PED_BONE_INDEX = 0x41A551CEC0BD72F7ull;
inline constexpr uint64_t GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD = 0x9CE61954D5D63565ull;
inline constexpr uint64_t GET_SAFE_COORD_FOR_PED = 0x75BE663549E37178ull;
inline constexpr uint64_t REQUEST_ANIM_DICT = 0xCDE06B4B579D5D52ull;
inline constexpr uint64_t HAS_ANIM_DICT_LOADED = 0xFF64BF35D8009017ull;
inline constexpr uint64_t REMOVE_ANIM_DICT = 0xAC5CC2B9B89CEBAFull;
inline constexpr uint64_t GET_HASH_KEY = 0x36D40BF6D8EA1B16ull;
inline constexpr uint64_t SET_PED_CAN_RAGDOLL = 0xA95AB1D54ED7C88Full;
inline constexpr uint64_t GET_WORLD_POSITION_OF_ENTITY_BONE = 0xCB97E35A7D305AF1ull;
inline constexpr uint64_t GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS = 0xD3651963B68394E5ull;
inline constexpr uint64_t SET_ENTITY_NO_COLLISION_ENTITY = 0x7DDC3C721FC840F9ull;
inline constexpr uint64_t APPLY_DAMAGE_TO_PED = 0x29C0E72B968EA831ull;
inline constexpr uint64_t SET_PED_COMBAT_ABILITY = 0xC94D0257389DD3F2ull;
inline constexpr uint64_t SET_PED_COMBAT_ATTRIBUTES = 0xF86A1FE660886B8Cull;
inline constexpr uint64_t GET_ENTITY_HEALTH = 0x158C3F087DC97878ull;
inline constexpr uint64_t SET_ENTITY_HEALTH = 0x742054EA53D89812ull;
inline constexpr uint64_t SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER = 0x22BE8DAB99B9F212ull;
inline constexpr uint64_t BLIP_ADD_FOR_ENTITY = 0x2591839EDC08B3D0ull;
inline constexpr uint64_t REMOVE_BLIP = 0xB8555AB50D3C3625ull;
inline constexpr uint64_t VI_CREATE_PED_ASYNC = 0x84FAC91ED5FE7B56ull;
// Scarlett has no true sync CREATE_PED; this hash is VI_CREATE_PED_ASYNC_V2 / _CREATE_PED_WITH_FLAGS.
inline constexpr uint64_t VI_CREATE_PED_ASYNC_V2 = 0x0565F19B487129C6ull;
inline constexpr uint64_t IS_MODEL_VALID = 0xF848F103C6D37271ull;
inline constexpr uint64_t IS_MODEL_IN_CDIMAGE = 0x8E930071290C4928ull;
inline constexpr uint64_t HAS_MODEL_LOADED = 0x622A2E49ED7C4747ull;
inline constexpr uint64_t REQUEST_MODEL = 0x9DB903CF05D701C5ull;
inline constexpr uint64_t SET_MODEL_AS_NO_LONGER_NEEDED = 0xD742B065B5269106ull;

// Visibility / drawable readiness (corroborated Scarlett natives).
inline constexpr uint64_t SET_ENTITY_VISIBLE = 0x37B27ED0E86B4B03ull;
inline constexpr uint64_t IS_ENTITY_VISIBLE = 0x805BFB3500369134ull;
inline constexpr uint64_t IS_ENTITY_VISIBLE_TO_SCRIPT = 0x1880CDE50DEC38DBull;
inline constexpr uint64_t IS_ENTITY_ON_SCREEN = 0x272487E09EC3EA2Aull;
inline constexpr uint64_t GET_ENTITY_ALPHA = 0xB050D415E44AFE9Dull;
inline constexpr uint64_t RESET_ENTITY_ALPHA = 0xB88626548BB4610Bull;
inline constexpr uint64_t SET_ENTITY_ALPHA = 0xE2618458F20896D4ull;
inline constexpr uint64_t GET_ENTITY_MODEL = 0x6DEF2C9A2589560Cull;
inline constexpr uint64_t IS_PED_READY_TO_RENDER = 0x273014C35F437051ull;
inline constexpr uint64_t GET_NUMBER_OF_STREAMING_REQUESTS = 0x5E5F5D677AF55278ull;
inline constexpr uint64_t REQUEST_COLLISION_AT_COORD = 0x9D5FCC36F5C8DF0Eull;
// Candidate names (unnamed handlers) — call under SEH; log fault if wrong.
inline constexpr uint64_t SET_PED_RANDOM_COMPONENT_VARIATION = 0x55B556B1A49A69CEull;  // Ped + i32
inline constexpr uint64_t SET_PED_DEFAULT_COMPONENT_VARIATION = 0x2D1DB6A23A7663B3ull;  // Ped (weak)

inline constexpr uint32_t REL_COMPANION = 0x880E50D5u;
inline constexpr uint32_t REL_PLAYER = 0x6F0783F5u;

inline constexpr uint64_t GET_ID_OF_THIS_THREAD = 0x9410969FAAADA3CBull;

// Known Scarlett 1.0.2.1 ped keys (models.tsv / ViceHook SPAWNING.md).
// player_story000_00 creates collision but often no drawable without outfit streaming.
inline constexpr uint64_t MODEL_PLAYER_STORY000_00 = 0x6B13B6B43F959856ull;
// Ambient human body — preferred for menu "Test: spawn human".
inline constexpr uint64_t MODEL_AMBIENT_MALEBODY = 0x64C136F030398043ull;
inline constexpr uint64_t MODEL_AMBIENT_FEMALEBODY = 0xC9888B65009B33B7ull;
// Companion Chop (GTA V homage) — good dog fallback.
inline constexpr uint64_t MODEL_CMP_CHOP_M_00 = 0x61DC03E7FFBA9BC1ull;

Ped player_ped();
int32_t player_index();
bool does_exist(Entity e);
bool is_dead(Entity e);
// The player cannot be hurt by peds of that relationship group (the pet's), whatever they do.
void set_damage_from_group(Entity e, bool can, uint32_t group);
bool damaged_by(Entity e, Entity by);
// Objects within radius of a point (at most 256): through a sphere volume and an item set, both freed again. The game's
// GET_CLOSEST_OBJECT_OF_TYPE misses some models (cocaine). False if the game would not make the volume.
bool objects_near(Vector3 at, float radius, std::vector<Entity>& out);  // since the game last cleared it
inline constexpr uint64_t SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP = 0x79B61FEAF10E504Eull;
inline constexpr uint64_t HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = 0xEEBC537984918413ull;
bool in_game();  // no loading screen, not faded out
inline constexpr uint64_t IS_SCREEN_FADED_IN = 0x0430B50DC8065BD9ull;
inline constexpr uint64_t GET_IS_LOADING_SCREEN_ACTIVE = 0x6F9A64F38E2B40A7ull;
Vector3 coords(Entity e);
float heading(Entity e);
Vector3 offset_from(Entity e, Vector3 off);
void set_mission(Entity e);
void set_invincible(Entity e, bool on);
void delete_entity(Entity& e);
// Ped delete on the script thread: SET_ENTITY_AS_MISSION_ENTITY then DELETE_ENTITY (VI ped slot).
void delete_ped(Entity& e);
bool in_any_vehicle(Ped p);
Vehicle vehicle_using(Ped p);
void set_blocking(Ped p, bool on);
void set_rel_group(Ped p, uint32_t g);
void set_rel_group_default(Ped p, uint32_t g);
uint32_t get_rel_group(Ped p);
void set_rel_between(int32_t rel, uint32_t a, uint32_t b);
int32_t get_player_group(int32_t player);
void set_ped_as_group_member(Ped p, int32_t group);
void remove_ped_from_group(Ped p);
void set_can_attack_friendly(Ped p, bool can, bool p2);
void set_ped_can_be_targetted_by_player(Ped p, int32_t player, bool on);
void set_ped_can_be_targetted(Ped p, bool on);
bool is_ped_in_combat(Ped p, Ped target);
Entity get_current_target_for_ped(Ped p);
Ped get_melee_target_for_ped(Ped p);
bool is_ped_responding_to_threat(Ped p);
void set_ped_owns_animal(Ped owner, Ped animal, int32_t p2);
void clear_ped_combat_group(Ped p);
void set_move_rate(Ped p, float r);
void clear_tasks(Ped p, bool immediate);
void task_follow(Ped p, Entity t);
void task_go_to(Ped p, Entity t);
void task_go_to_entity(Ped p, Entity t, float stop_at, float speed);  // TASK_GO_TO_ENTITY, stops this near
void task_stand(Ped p, int32_t ms);
// Wander within radius of center; min_len = shortest walk (m), wait_s = pause between walks (s).
void task_wander_in_area(Ped p, Vector3 center, float radius, float min_len, float wait_s);
void task_combat(Ped p, Entity t, bool animal);
void task_enter_veh(Ped p, Vehicle v, int32_t seat);
void task_leave_any(Ped p);
void task_leave_veh(Ped p, Vehicle v, int32_t flags);
void set_ped_into_vehicle(Ped p, Vehicle v, int32_t seat);
bool seat_free(Vehicle v, int32_t seat);
bool is_ped_in_vehicle(Ped p, Vehicle v, bool at_get_in);
bool get_closest_ped(Vector3 pos, float radius, Ped& out);
bool is_entity_a_ped(Entity e);
int32_t entity_bone_index_by_name(Entity e, uint32_t name_hash);
void attach_to_entity(Entity child, Entity parent, int32_t bone, Vector3 offset, Vector3 rot, bool soft,
                      bool collision, bool is_ped);
void detach_entity(Entity e, bool dynamic, bool collision);
bool is_attached(Entity e);
void freeze_position(Entity e, bool on);
void set_collision(Entity e, bool enabled, bool keep_physics);
void set_coords(Entity e, Vector3 pos, bool clear_area);
void set_coords_no_offset(Entity e, Vector3 pos);
void set_heading(Entity e, float heading);
int32_t ped_bone_index(Ped p, int32_t bone_id);
bool get_ground_z(Vector3 coords, float* out_z);
bool get_safe_coord(Vector3 coords, bool on_ground, Vector3* out, int32_t flags);
void request_anim_dict(int32_t dict_hash);
bool has_anim_dict_loaded(int32_t dict_hash);
void remove_anim_dict(int32_t dict_hash);
uint32_t get_hash_key(const char* s);
void set_can_ragdoll(Ped p, bool on);
Vector3 world_pos_of_bone(Entity e, int32_t bone);
Vector3 offset_from_world(Entity e, Vector3 world);
void set_no_collision_entity(Entity a, Entity b, bool this_frame_only);
void apply_damage_to_ped(Ped victim, float damage, bool armor, Entity source);
void set_ped_combat_ability(Ped p, int32_t ability);
void set_ped_combat_attributes(Ped p, int32_t attr, bool on);
int32_t get_entity_health(Entity e);
int32_t get_entity_max_health(Entity e);
inline constexpr uint64_t GET_ENTITY_MAX_HEALTH = 0x92E8F3C3EA28A89Full;
void set_entity_health(Entity e, int32_t health);
void set_ai_melee_weapon_damage_modifier(float mod);
uint32_t joaat(const char* s);
bool free_aiming(int32_t player);
bool free_aiming_at(int32_t player, Entity e);  // IS_PLAYER_FREE_AIMING_AT_ENTITY
void task_knocked_out(Ped p, bool permanently);  // TASK_KNOCKED_OUT (entity, int, bool)
bool is_ragdoll(Ped p);
// Watcher: a one-entity native's raw first return cell, and GET_IS_TASK_ACTIVE.
uint64_t call_entity_raw(uint64_t native, Entity e);
Entity call_entity_entity(uint64_t native, Entity e);
bool is_task_active(Ped p, int32_t task);
// True while the game runs this ped's AI. A ped being streamed out still passes DOES_ENTITY_EXIST, but has no
// tasks, and GET_MELEE_TARGET_FOR_PED / GET_CURRENT_TARGET_FOR_PED on it access-violate inside the game. Swallowing
// that left the script thread hung and the game crashed (2026-12-16). Check this before calling either.
bool ped_simulated(Ped p);
// The game's own "grapple this ped" orders. Both take one pointer to a 0x44-byte block; layout read from the
// 1.0.2.1 executable (handlers at +0x44c67f0 / +0x44c7d80, copied field by field at +0x37c0750):
//   0x00 ped, 0x10 target, 0x20-0x22 three bools, 0x24 action/style hash (0 or unknown = the game picks),
//   0x28 int, 0x2c two floats, 0x34 int, 0x38 float + 0x3c int (only used when 0x24 is 0), 0x40 flags.
// 0x20 = 1 (no wrapper task, two more task flags) landed only 1 of 10 tries on a dog, all zero 25 of 38.
// TASK_PUT_PED_DIRECTLY_INTO_GRAPPLE is no use for a dog: 7 of 7 tries in game let go within 0.2 s.
// False after a fault; then never called again.
bool task_grapple(Ped p, Ped target);
inline constexpr uint64_t TASK_GRAPPLE = 0x310515848865D005ull;
bool entity_int_bool(uint64_t native, Entity e, int32_t i);  // any (entity, int) -> bool getter
inline constexpr uint64_t GET_PED_COMBAT_ATTRIBUTE = 0x91D61B1C33D4DFA6ull;
inline constexpr uint64_t GET_PED_CONFIG_FLAG = 0x376D4AEC811ACEE7ull;
inline constexpr uint64_t GET_PED_COMBAT_MOVEMENT = 0x03514C0A2156DBEDull;
inline constexpr uint64_t GET_PED_COMBAT_RANGE = 0x2471D05F0626080Dull;
inline constexpr uint64_t GET_PED_INTERACTION_PERSONALITY = 0x4507736D2852C381ull;
// Living peds and animals the game tracks around p (GET_PED_NEARBY_PEDS), p itself not included. The native does not
// fill a caller's array: it stores a pointer to a new list object of the game's own. Layout read from the 1.0.2.1
// executable (+0x4bead50, +0xe5eee0): +0x08 count, +0x0c capacity, +0x10 entry size (16), +0x28 entries.
std::vector<Entity> nearby_peds(Ped p);
// How a feels about b: 0 companion, 1 respect, 2 like, 3 neutral, 4 dislike, 5 hate (the numbers SET_RELATIONSHIP_
// BETWEEN_GROUPS takes); also 0 when the game cannot tell. *ok is false after a fault.
uint32_t relationship(Ped a, Ped b, bool* ok);
inline constexpr uint64_t GET_RELATIONSHIP_BETWEEN_PEDS = 0xF1508EDE145A52C5ull;
// Scenario = an ambient pose or activity, by joaat of its name (ANIMAL_DOG_SIT, ANIMAL_DOG_SLEEP, ...).
void start_scenario(Ped p, uint32_t scenario);
bool using_scenario(Ped p, uint32_t scenario);
inline constexpr uint64_t TASK_START_SCENARIO_IN_PLACE_HASH = 0xEDD6EAB0ADB4ABC9ull;
inline constexpr uint64_t IS_PED_USING_SCENARIO_HASH = 0xA837DD93CB2953EEull;
uint32_t equipped_look(Ped p);  // the outfit it wears
inline constexpr uint64_t GET_EQUIPPED_OUTFIT_FOR_PED = 0xC876053467457493ull;
inline constexpr uint64_t REQUEST_OUTFIT_FROM_PED = 0x0D705C30D6E46F42ull;       // (ped, outfit, 0, task token) -> task
inline constexpr uint64_t APPLY_INVENTORY_ITEM_TO_PED = 0x33E80177B03DA5B6ull;   // (ped, outfit handle, flags)
inline constexpr uint64_t RELEASE_OUTFIT = 0x73D9CF64D8561193ull;                // (outfit handle)
bool weapon_valid(uint32_t weapon);
bool has_weapon(Ped p, uint32_t weapon);
void equip_weapon(Ped p, uint32_t weapon);
inline constexpr uint64_t IS_WEAPON_VALID = 0xA30CCB4C6C838EE9ull;
inline constexpr uint64_t HAS_PED_GOT_WEAPON = 0x770BD74372134FD0ull;
inline constexpr uint64_t SET_CURRENT_PED_WEAPON = 0xAB6883F352096D4Dull;
inline constexpr uint64_t VI_GIVE_ITEM_TO_PED_ASYNC = 0xF6B90B9A3B4F8493ull;
void set_leg_ik(Ped p, int32_t mode);  // 0 off, 2 full: feet reach for the ground
inline constexpr uint64_t SET_PED_LEG_IK_MODE = 0x900601423C690A47ull;
// A scenario point that belongs to an entity and moves with it; at and heading are in the entity's space.
Entity create_scenario_point_on(Entity on, uint32_t scenario, Vector3 at, float heading);
bool scenario_point_exists(Entity point);
Vector3 scenario_point_coords(Entity point);  // in the world
void delete_scenario_point(Entity point);
void use_scenario_point(Ped p, Entity point);  // be there at once, until told otherwise
// Read from the 1.0.2.1 executable: (entity, id to use or 0 for a new one, ...); fails if that id is taken.
inline constexpr uint64_t CREATE_SCENARIO_POINT_HASH_ATTACHED_TO_ENTITY = 0x658BF9B286B54EC8ull;
inline constexpr uint64_t DOES_SCENARIO_POINT_EXIST = 0x69186B2E7BEB8A53ull;
inline constexpr uint64_t GET_SCENARIO_POINT_COORDS = 0xDE9F8FD657BAD22Cull;
inline constexpr uint64_t DELETE_SCENARIO_POINT = 0xB0A5FD7C7E6B7201ull;  // takes a pointer to the handle
inline constexpr uint64_t TASK_USE_SCENARIO_POINT = 0xB4957DE3332519CDull;
// Out of a pose quickly, turning to a point on the way. False if it is in none.
bool leave_scenario_to(Ped p, Vector3 towards);
inline constexpr uint64_t SET_PED_SHOULD_PLAY_QUICK_SCENARIO_EXIT = 0x6D68EE83B9C7FCBDull;
void leave_scenario(Ped p);  // get up from a pose the normal way
inline constexpr uint64_t SET_PED_SHOULD_PLAY_NORMAL_SCENARIO_EXIT = 0xB0D524675C56D663ull;
float camera_heading();  // degrees, as GET_ENTITY_HEADING
inline constexpr uint64_t GET_GAMEPLAY_CAM_ROT = 0xA7D6A859FDAD2D4Aull;
void task_bark(Ped p, Entity at);
// Ambient speech, which is where a dog's own barks come from.
void stop_speaking(Ped p, bool stop);  // STOP_PED_SPEAKING: true = no ambient speech
bool speech_playing(Ped p);            // IS_ANY_SPEECH_PLAYING
void stop_speech(Ped p);               // STOP_CURRENT_PLAYING_SPEECH and _AMBIENT_SPEECH
uint32_t last_speech(Ped p);           // _GET_LAST_PLAYED_SPEECH_FOR_PED
void task_turn_to(Ped p, Entity at, int32_t ms);
inline constexpr uint64_t TASK_BARK = 0xC94D0C0D7C403E07ull;
inline constexpr uint64_t TASK_TURN_PED_TO_FACE_ENTITY = 0xEEACAC53A52DC2BFull;
uint32_t held_weapon(Ped p);                    // 0 = nothing in hand
Entity held_weapon_entity(Ped p);               // the object in the hand
uint32_t weapon_group(uint32_t weapon);
Entity closest_object(Vector3 at, float radius, uint64_t model);
Vector3 forward_vector(Entity e);
void task_go_to_coord(Ped p, Vector3 at, float speed);
int32_t interior_of(Entity e);  // GET_INTERIOR_FROM_ENTITY: 0 = outside, or no interior
inline constexpr uint64_t GET_PED_CURRENT_HELD_WEAPON = 0xA8FED2547BDA3A0Full;
inline constexpr uint64_t GET_CURRENT_PED_WEAPON_ENTITY_INDEX = 0x650F4A03C4C6F56Cull;
inline constexpr uint64_t GET_WEAPONTYPE_GROUP = 0xAE6600DA1235EB35ull;
inline constexpr uint64_t GET_CLOSEST_OBJECT_OF_TYPE = 0xB6C9BC961EBC05DDull;
inline constexpr uint64_t GET_ENTITY_FORWARD_VECTOR = 0xA44F6468DBED263Full;
inline constexpr uint64_t TASK_GO_TO_COORD_ANY_MEANS = 0x8705C177A43BB734ull;
bool is_boat(Vehicle v);
bool is_on_vehicle(Ped p);  // standing on one (a deck, a truck bed), not seated
inline constexpr uint64_t IS_THIS_MODEL_A_BOAT = 0xA48BC4EA86630383ull;  // 64-bit model key
inline constexpr uint64_t IS_PED_ON_VEHICLE = 0x8671A054988DD514ull;
inline constexpr uint64_t IS_PED_FATALLY_INJURED = 0xA912A57F27C6BAF8ull;
inline constexpr uint64_t IS_PED_IN_WRITHE = 0xD91829BF21492ADEull;
inline constexpr uint64_t WAS_PED_KNOCKED_OUT = 0x153112DE9E89808Cull;
inline constexpr uint64_t IS_PED_CUFFED = 0x436EF97A8B1AA64Cull;
// World position -> screen, 0..1 each way. False when it is off screen.
bool screen_pos(Vector3 at, float* x, float* y);
inline constexpr uint64_t GET_SCREEN_COORD_FROM_WORLD_COORD = 0x3374F13934AF2850ull;
inline constexpr uint64_t GET_PED_NEARBY_PEDS = 0x8173B594DC070A03ull;
inline constexpr uint64_t GET_IS_ANIMAL = 0x0BAB99D665EFF0E3ull;
inline constexpr uint64_t IS_PED_IN_MELEE_COMBAT = 0xE152AEA6B1DF64D3ull;
inline constexpr uint64_t GET_PED_IS_GRAPPLING = 0xEE449C98F1661C40ull;
inline constexpr uint64_t GET_PED_IS_BEING_GRAPPLED = 0x4A74FBEAC42030DAull;
inline constexpr uint64_t GET_PED_GRAPPLE_STATE = 0x68E5597FDCEE0EA2ull;
inline constexpr uint64_t GET_PED_GRAPPLE_STYLE = 0xF0290C1C8AC4EA52ull;  // nativedb: guide
inline constexpr uint64_t GET_PED_GRAPPLER = 0x9DD62CE82F48514Aull;       // nativedb: guide
inline constexpr uint64_t GET_IS_TASK_ACTIVE = 0x3855BEAA4F89FCCEull;
bool free_aim_target(int32_t player, Entity& out);
bool player_target(int32_t player, Entity& out);
int32_t blip_add(Entity e);
void blip_remove(int32_t& blip);

// Model streaming (64-bit Scarlett keys — push whole u64).
bool is_model_valid(uint64_t model);
bool is_model_in_cdimage(uint64_t model);
bool has_model_loaded(uint64_t model);
void request_model(uint64_t model);
void set_model_no_longer_needed(uint64_t model);

// Visibility / drawable.
void set_entity_visible(Entity e, bool on);
bool is_entity_visible(Entity e);
bool is_entity_visible_to_script(Entity e);
bool is_entity_on_screen(Entity e);
int32_t get_entity_alpha(Entity e);
void reset_entity_alpha(Entity e);
void set_entity_alpha(Entity e, int32_t alpha, bool skin);
uint64_t get_entity_model(Entity e);
bool is_ped_ready_to_render(Ped p);
uint32_t get_number_of_streaming_requests();
void request_collision_at_coord(Vector3 pos);
// Component variation candidates — return false if native faulted.
bool try_set_ped_default_component_variation(Ped p);
bool try_set_ped_random_component_variation(Ped p, int32_t p1);

}  // namespace cp::natives
