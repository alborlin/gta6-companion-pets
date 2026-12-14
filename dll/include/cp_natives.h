#pragma once
#include "cp_invoker.h"
#include "cp_types.h"

namespace cp::natives {

inline constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77ull;
inline constexpr uint64_t GET_PLAYER_INDEX = 0x26A8372BB81C7A4Full;
inline constexpr uint64_t GET_FRAME_COUNT = 0x030EFF3E882056A7ull;
inline constexpr uint64_t IS_PLAYER_FREE_AIMING = 0xB41E31626C906982ull;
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
inline constexpr uint64_t SET_RELATIONSHIP_BETWEEN_GROUPS = 0xC8A5C85240DA1476ull;
inline constexpr uint64_t SET_PED_MOVE_RATE_OVERRIDE = 0x5AF5C62EF7A407F0ull;
inline constexpr uint64_t CLEAR_PED_TASKS = 0xE9500D321E10C3EDull;
inline constexpr uint64_t CLEAR_PED_TASKS_IMMEDIATELY = 0x834CDF67555CB075ull;
inline constexpr uint64_t TASK_FOLLOW_TO_OFFSET_OF_ENTITY = 0xCA847381CFB51BD1ull;
inline constexpr uint64_t TASK_GO_TO_ENTITY = 0x14F2E77D95F8EDBAull;
inline constexpr uint64_t TASK_STAND_STILL = 0x126CE6A66E641EC1ull;
inline constexpr uint64_t TASK_COMBAT_PED = 0xF8453B7B0E991B7Bull;
inline constexpr uint64_t TASK_COMBAT_ANIMAL_CHARGE_PED = 0x30660C9711C55BEBull;
inline constexpr uint64_t TASK_ENTER_VEHICLE = 0xB92F63573DF1AF55ull;
inline constexpr uint64_t TASK_LEAVE_ANY_VEHICLE = 0xC090DDB8AFB2AB20ull;
inline constexpr uint64_t IS_VEHICLE_SEAT_FREE = 0x355B131B1FAD3E4Eull;
inline constexpr uint64_t BLIP_ADD_FOR_ENTITY = 0x2591839EDC08B3D0ull;
inline constexpr uint64_t REMOVE_BLIP = 0xB8555AB50D3C3625ull;
inline constexpr uint64_t VI_CREATE_PED_ASYNC = 0x84FAC91ED5FE7B56ull;

inline constexpr uint32_t REL_COMPANION = 0x880E50D5u;
inline constexpr uint32_t REL_PLAYER = 0x6F0783F5u;

inline constexpr uint64_t GET_ID_OF_THIS_THREAD = 0x9410969FAAADA3CBull;

Ped player_ped();
int32_t player_index();
bool does_exist(Entity e);
bool is_dead(Entity e);
Vector3 coords(Entity e);
float heading(Entity e);
Vector3 offset_from(Entity e, Vector3 off);
void set_mission(Entity e);
void set_invincible(Entity e, bool on);
void delete_entity(Entity& e);
bool in_any_vehicle(Ped p);
Vehicle vehicle_using(Ped p);
void set_blocking(Ped p, bool on);
void set_rel_group(Ped p, uint32_t g);
void set_rel_between(int32_t rel, uint32_t a, uint32_t b);
void set_move_rate(Ped p, float r);
void clear_tasks(Ped p, bool immediate);
void task_follow(Ped p, Entity t);
void task_go_to(Ped p, Entity t);
void task_stand(Ped p, int32_t ms);
void task_combat(Ped p, Entity t, bool animal);
void task_enter_veh(Ped p, Vehicle v, int32_t seat);
void task_leave_any(Ped p);
bool seat_free(Vehicle v, int32_t seat);
bool free_aiming(int32_t player);
bool free_aim_target(int32_t player, Entity& out);
bool player_target(int32_t player, Entity& out);
int32_t blip_add(Entity e);
void blip_remove(int32_t& blip);

}  // namespace cp::natives
