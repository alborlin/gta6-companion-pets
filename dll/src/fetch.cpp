#include "cp_fetch.h"
#include "cp_i18n.h"
#include "cp_log.h"
#include "cp_natives.h"
#include "cp_overlay.h"
#include "cp_pet.h"
#include "cp_spawn.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <windows.h>

namespace cp {
namespace {

enum class FetchPhase {
    Idle,
    Validating,
    SpawningHand,   // waiting object spawn for hand attach
    Holding,        // ball in player's hand (prop) or weapon equipped
    Thrown,         // in flight
    Landed,         // waiting pet approach
    Going,          // pet running to ball
    SpawningMouth,  // re-spawn/attach for mouth (reuse entity when possible)
    Picked,         // ball on mouth, returning
    Returning
};

struct BallCand {
    const char* name;
    uint64_t hash64;
};

struct WeaponCand {
    const char* name;
    uint32_t hash32;
};

// Scarlett 1.0.2.1 prop archetypes (prop_am_*). MM3-x64-128 low64 of lowercase name.
// Source: ragetools/vi-data objects.json (xboxsx-930). GTA V names like prop_tennis_ball are absent.
constexpr BallCand kBallProps[] = {
    // Preferred mouth-sized toys / balls
    {"prop_am_dog_toy_02a", 0xD4A25BD38D95749Dull},
    {"prop_am_tennis_ball_01a", 0xD3E70FDD6ED1B640ull},
    {"prop_am_baseball_ball_01a", 0x283E167162F0C3E0ull},
    {"prop_am_dog_toy_01a", 0x928501096C686D2Eull},
    {"prop_am_pool_ball_01a", 0x05225D29F4E69C85ull},
    {"prop_am_golf_ball_01a", 0x0CA1156CC57EFC26ull},
    {"prop_am_golf_ball_02a", 0x26982A33DB4C928Eull},
    {"prop_am_dog_bone_01a", 0x52F21E32E3C5F605ull},
    {"prop_am_flying_disc_01a", 0x09988C074D0943B4ull},
    {"prop_am_football_mini_01a", 0xC070638079135086ull},
    {"prop_am_soccerball_01a", 0xDF99D34F668F14AAull},
    {"prop_am_basketball_01a", 0x0DEC53ACCA6F7770ull},
    {"prop_am_volleyball_01a", 0xFDC1F0FEA0040BD2ull},
    {"prop_am_football_01a", 0xFB0A92EFEEE70262ull},
    {"prop_am_bowling_ball_01a", 0x2A416CAECDFE9AC9ull},
    {"prop_am_beachball_01a", 0xE5F2391D468C4722ull},
    {"prop_am_cannon_ball_01a", 0xA7106ED7D653AC1Eull},
    // Fallback small props (bone / can / bottle / stick / stone)
    {"prop_am_ie_mm_bone_01a", 0x25A2A70BB47E53E2ull},
    {"prop_am_soda_sprunk_can_01a", 0x4E07B2B051C6450Bull},
    {"prop_am_soda_ecola_can_01a", 0x84A9F8E70E6A9462ull},
    {"prop_am_beer_piswasser_bottle_01a", 0x7159BF7563C1CF5Full},
    {"prop_am_beer_logger_bottle_01a", 0x408C424D226CF62Dull},
    {"prop_am_drum_stick_01a", 0xC58D96809D1C8745ull},
    {"prop_am_cs_sagestick_01a", 0x2F266C9BD4B56532ull},
    {"prop_am_cs_coa_firepit_stone_01a", 0x9AF25B6D1DB19B53ull},
    {"prop_am_rub_rubble_03a", 0x47F679F6601BA193ull},
};

// JOAAT32 Scarlett sports weapons (not GTA V WEAPON_BALL / weaponspec_* keys).
constexpr WeaponCand kBallWeapons[] = {
    {"weapon_sports_basketball", 0x2CB4FDBEu},
    {"weapon_sports_volleyball", 0xD5AC2328u},
    {"weapon_sports_flying_disc", 0x19B78236u},
    {"weapon_sports_american_football", 0x056AB8BDu},
    {"weapon_sports_tennis_racket", 0x359273ABu},
    {"weapon_sports_golfclub", 0x0B7318B4u},
};

constexpr int32_t kBoneRHand = 57005;
constexpr int32_t kBoneHead = 31086;
constexpr int32_t kBoneNeck = 39317;
constexpr int32_t kBoneJaw = 46240;
constexpr ULONGLONG kLandGraceMs = 1500;
constexpr ULONGLONG kFetchTimeoutMs = 20000;
constexpr float kLandSpeed = 0.5f;
constexpr float kPickupDist = 1.2f;
constexpr float kReturnDist = 2.0f;
constexpr float kThrowSpeed = 16.f;

FetchPhase g_phase = FetchPhase::Idle;
Entity g_ball{};
uint64_t g_ball_model = 0;
const char* g_ball_model_name = nullptr;
uint32_t g_weapon_hash = 0;
const char* g_weapon_name = nullptr;
bool g_weapon_mode = false;
bool g_validated = false;
bool g_validate_started = false;
int g_validate_weapon_i = 0;
int g_validate_prop_i = 0;
int g_prop_try = 0;
uint8_t g_prop_ok[sizeof(kBallProps) / sizeof(kBallProps[0])]{};
int g_prop_ok_n = 0;
ULONGLONG g_thrown_at = 0;
ULONGLONG k_fetch_deadline = 0;
ULONGLONG g_last_go_task = 0;
ULONGLONG g_last_give_ms = 0;
bool g_give_after_validate = false;
bool g_req_toggle = false;   // hotkey/menu sets this; fetch_tick consumes it (no natives in cmd)
bool g_hand_follow = false;  // SET_ENTITY_COORDS follow — skip ATTACH_ENTITY_TO_ENTITY (unverified arg layout)
bool g_mouth_follow = false; // same for pet mouth while Returning
int g_mouth_bone = -1;
const char* g_mouth_bone_name = "none";
Vector3 g_ball_pos{};
bool g_logged_thrown = false;

constexpr ULONGLONG kGiveDebounceMs = 450;
constexpr int kValidatePerTick = 1;  // never slam 26 model checks in one script tick

float dist3(Vector3 a, Vector3 b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

Vector3 throw_dir_from_cam_or_player(Ped player) {
    Vector3 rot{};
    if (natives::try_gameplay_cam_rot(&rot)) {
        // rot: pitch (x), roll (y), yaw (z) in degrees — GTA convention.
        const float deg = 0.01745329251f;
        float yaw = rot.z * deg;
        float pitch = rot.x * deg;
        float cp = std::cos(pitch);
        return Vector3::make(-std::sin(yaw) * cp, std::cos(yaw) * cp, std::sin(pitch));
    }
    float h = natives::heading(player) * 0.01745329251f;
    return Vector3::make(-std::sin(h), std::cos(h), 0.25f);
}

void destroy_ball_entity() {
    if (!g_ball.valid()) return;
    __try {
        if (natives::is_attached(g_ball)) natives::detach_entity(g_ball, true, true);
        if (natives::does_exist(g_ball)) {
            natives::delete_object(g_ball);
            if (g_ball.valid()) natives::delete_entity(g_ball);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("fetch: destroy ball faulted");
    }
    g_ball = {};
}

void clear_weapon_projectiles() {
    if (!g_weapon_hash) return;
    __try {
        natives::remove_all_projectiles_of_type(g_weapon_hash, false);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void reset_fetch_state() {
    if (object_spawn_busy()) object_spawn_cancel();
    destroy_ball_entity();
    clear_weapon_projectiles();
    g_phase = FetchPhase::Idle;
    g_weapon_mode = false;
    g_thrown_at = 0;
    k_fetch_deadline = 0;
    g_last_go_task = 0;
    g_logged_thrown = false;
    g_ball_pos = {};
    g_prop_try = 0;
    g_give_after_validate = false;
    g_hand_follow = false;
    g_mouth_follow = false;
}

void start_lazy_validate() {
    if (g_validated || g_validate_started) return;
    g_validate_started = true;
    g_validate_weapon_i = 0;
    g_validate_prop_i = 0;
    g_prop_ok_n = 0;
    g_ball_model = 0;
    g_ball_model_name = nullptr;
    std::memset(g_prop_ok, 0, sizeof(g_prop_ok));
    logf("fetch: lazy validate start (spread across ticks, %d prop + %d weapon cands)",
         (int)(sizeof(kBallProps) / sizeof(kBallProps[0])),
         (int)(sizeof(kBallWeapons) / sizeof(kBallWeapons[0])));
}

// Probe at most kValidatePerTick candidates per script tick. Returns true when fully done.
bool advance_validate_tick() {
    if (g_validated) return true;
    if (!g_validate_started) start_lazy_validate();

    constexpr int nweapons = (int)(sizeof(kBallWeapons) / sizeof(kBallWeapons[0]));
    constexpr int nprops = (int)(sizeof(kBallProps) / sizeof(kBallProps[0]));
    int budget = kValidatePerTick;

    while (budget-- > 0 && g_validate_weapon_i < nweapons) {
        auto& w = kBallWeapons[g_validate_weapon_i++];
        bool thr = false, got = false;
        logf("fetch: before IS_WEAPON_VALID/throwable %s", w.name);
        __try {
            thr = natives::is_weapon_throwable(w.hash32);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            thr = false;
        }
        Ped player = natives::player_ped();
        if (player.valid()) {
            logf("fetch: before HAS_PED_GOT_WEAPON %s", w.name);
            __try {
                got = natives::has_ped_got_weapon(player, w.hash32);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                got = false;
            }
        }
        logf("fetch: weapon cand %s hash=0x%08X throwable=%d has=%d", w.name, (unsigned)w.hash32, (int)thr,
             (int)got);
    }

    while (budget-- > 0 && g_validate_prop_i < nprops) {
        int i = g_validate_prop_i++;
        auto& p = kBallProps[i];
        bool valid = false, in_cd = false;
        logf("fetch: before IS_MODEL_VALID %s", p.name);
        __try {
            valid = natives::is_model_valid(p.hash64);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            valid = false;
        }
        logf("fetch: before IS_MODEL_IN_CDIMAGE %s", p.name);
        __try {
            in_cd = natives::is_model_in_cdimage(p.hash64);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            in_cd = false;
        }
        g_prop_ok[i] = (valid || in_cd) ? 1 : 0;
        logf("fetch: prop cand %s hash=0x%016llX VALID=%d CDIMAGE=%d", p.name, (unsigned long long)p.hash64,
             (int)valid, (int)in_cd);
        if (g_prop_ok[i]) {
            g_prop_ok_n++;
            if (!g_ball_model) {
                g_ball_model = p.hash64;
                g_ball_model_name = p.name;
                g_prop_try = i + 1;
            }
        }
    }

    if (g_validate_weapon_i >= nweapons && g_validate_prop_i >= nprops) {
        g_validated = true;
        if (g_ball_model)
            logf("fetch: selected prop %s 0x%016llX (%d valid of %d)", g_ball_model_name,
                 (unsigned long long)g_ball_model, g_prop_ok_n, nprops);
        else
            logf("fetch: WARNING no valid fetch prop in cdimage (%d probed)", nprops);
        return true;
    }
    return false;
}

#if 0  // Disabled: weapon_sports_* collection natives hard-crashed on RONIN (no log after world online).
bool try_weapon_give(Ped player) {
    uint32_t reason = natives::joaat("LoadOut");
    for (auto& w : kBallWeapons) {
        bool thr = false;
        __try {
            thr = natives::is_weapon_throwable(w.hash32);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            thr = false;
        }
        logf("fetch: try weapon give %s throwable=%d", w.name, (int)thr);
        __try {
            natives::give_weapon_collection_to_ped(player, w.hash32, reason);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            logf("fetch: give_weapon_collection faulted for %s", w.name);
        }
        __try {
            natives::set_current_ped_weapon(player, w.hash32, true);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            logf("fetch: set_current_ped_weapon faulted for %s", w.name);
        }
        bool got = false;
        uint32_t cur = 0;
        __try {
            got = natives::has_ped_got_weapon(player, w.hash32);
            natives::get_current_ped_weapon(player, &cur);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        logf("fetch: after give %s has=%d current=0x%08X", w.name, (int)got, (unsigned)cur);
        if (got || cur == w.hash32 || thr) {
            if (got || cur == w.hash32) {
                g_weapon_hash = w.hash32;
                g_weapon_name = w.name;
                g_weapon_mode = true;
                logf("fetch: weapon path armed with %s 0x%08X", w.name, (unsigned)w.hash32);
                return true;
            }
            if (!g_weapon_hash) {
                g_weapon_hash = w.hash32;
                g_weapon_name = w.name;
            }
        }
    }
    return false;
}
#endif

bool entity_exists_seh(Entity e) {
    if (!e.valid()) return false;
    bool ok = false;
    __try {
        ok = natives::does_exist(e);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

int resolve_hand_bone(Ped player) {
    logf("fetch: before GET_PED_BONE_INDEX RHand id=%d", kBoneRHand);
    int bone = -1;
    __try {
        bone = natives::ped_bone_index(player, kBoneRHand);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        bone = -1;
        logf("fetch: GET_PED_BONE_INDEX RHand faulted");
    }
    if (bone > 0) return bone;

    logf("fetch: before GET_ENTITY_BONE_INDEX_BY_NAME SKEL_R_Hand");
    __try {
        bone = natives::entity_bone_index_by_name(player, natives::joaat("SKEL_R_Hand"));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        bone = -1;
    }
    if (bone >= 0) {
        logf("fetch: hand bone fallback SKEL_R_Hand index=%d", bone);
        return bone;
    }

    logf("fetch: before GET_ENTITY_BONE_INDEX_BY_NAME PH_R_Hand");
    __try {
        bone = natives::entity_bone_index_by_name(player, natives::joaat("PH_R_Hand"));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        bone = -1;
    }
    if (bone >= 0) {
        logf("fetch: hand bone fallback PH_R_Hand index=%d", bone);
        return bone;
    }

    logf("fetch: hand bone missing — using index 0");
    return 0;
}

// Safer than ATTACH_ENTITY_TO_ENTITY (arg layout not verified against Scarlett's 6820 natives).
// Place the ball in front of the player and optionally follow the hand each tick via SET_ENTITY_COORDS.
bool place_ball_in_front(Entity ball, Ped player) {
    if (!entity_exists_seh(ball) || !entity_exists_seh(player)) {
        logi("fetch: place refused — invalid entity ball.valid=%d player.valid=%d", (int)ball.valid(),
             (int)player.valid());
        return false;
    }
    (void)resolve_hand_bone(player);  // probe/log only — we do not ATTACH
    Vector3 pos = natives::offset_from(player, Vector3::make(0.30f, 0.55f, 0.20f));
    logi("fetch: before set_entity_visible (place)");
    __try {
        natives::set_entity_visible(ball, true);
        natives::set_collision(ball, false, true);
        natives::freeze_position(ball, true);
        logi("fetch: before SET_ENTITY_COORDS_NO_OFFSET place=(%.2f,%.2f,%.2f)", pos.x, pos.y, pos.z);
        natives::set_coords_no_offset(ball, pos);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logi("fetch: place_ball_in_front faulted");
        return false;
    }
    g_hand_follow = true;
    logi("fetch: ball placed in front (hand-follow via coords, no ATTACH)");
    return entity_exists_seh(ball);
}

void tick_hand_follow() {
    if (!g_hand_follow || g_weapon_mode || !g_ball.valid()) return;
    Ped player = natives::player_ped();
    if (!entity_exists_seh(player) || !entity_exists_seh(g_ball)) {
        g_hand_follow = false;
        return;
    }
    Vector3 pos = natives::offset_from(player, Vector3::make(0.25f, 0.45f, 0.22f));
    __try {
        natives::set_coords_no_offset(g_ball, pos);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logi("fetch: hand-follow SET_ENTITY_COORDS faulted — stop follow");
        g_hand_follow = false;
    }
}

// Kept name for mouth/return call sites; hand path uses place_ball_in_front (no ATTACH).
bool attach_ball_to_hand(Entity ball, Ped player) { return place_ball_in_front(ball, player); }

int find_mouth_bone(Ped pet) {
    struct Try {
        const char* name;
        int32_t id;       // GET_PED_BONE_INDEX id, or -1 to skip
        const char* bname;  // GET_ENTITY_BONE_INDEX_BY_NAME
    };
    Try tries[] = {
        {"SKEL_Head", kBoneHead, "SKEL_Head"},
        {"IK_Head", 12844, "IK_Head"},
        {"FB_Jaw_0", -1, "FB_Jaw_0"},
        {"MH_Mouth", -1, "MH_Mouth"},
        {"Jaw", kBoneJaw, "Jaw"},
        {"SKEL_Neck_1", kBoneNeck, "SKEL_Neck_1"},
        {"PH_Head", -1, "PH_Head"},
        {"head", -1, "head"},
        {"mouth", -1, "mouth"},
    };
    int best = -1;
    const char* best_name = "none";
    for (auto& t : tries) {
        int by_id = -1, by_name = -1;
        if (t.id >= 0) {
            __try {
                by_id = natives::ped_bone_index(pet, t.id);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                by_id = -1;
            }
        }
        __try {
            by_name = natives::entity_bone_index_by_name(pet, natives::joaat(t.bname));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            by_name = -1;
        }
        logf("fetch: mouth bone cand %s id=%d ped_index=%d name_hash_index=%d", t.name, t.id, by_id, by_name);
        if (best < 0) {
            if (by_name >= 0) {
                best = by_name;
                best_name = t.bname;
            } else if (by_id > 0) {
                best = by_id;
                best_name = t.name;
            }
        }
    }
    g_mouth_bone = best >= 0 ? best : 0;
    g_mouth_bone_name = best_name;
    logf("fetch: mouth bone chosen %s index=%d", g_mouth_bone_name, g_mouth_bone);
    return g_mouth_bone;
}

// No ATTACH_ENTITY_TO_ENTITY — arg layout unverified on Scarlett 6820; coords-follow instead.
bool place_ball_at_mouth(Entity ball, Ped pet) {
    (void)find_mouth_bone(pet);  // probe/log only
    if (!entity_exists_seh(ball) || !entity_exists_seh(pet)) return false;
    Vector3 pos = natives::offset_from(pet, Vector3::make(0.05f, 0.35f, 0.45f));
    __try {
        natives::set_collision(ball, false, true);
        natives::freeze_position(ball, true);
        natives::set_entity_visible(ball, true);
        natives::set_coords_no_offset(ball, pos);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logi("fetch: mouth place faulted");
        return false;
    }
    g_mouth_follow = true;
    logi("fetch: ball placed at mouth (coords-follow, no ATTACH)");
    return true;
}

void tick_mouth_follow() {
    if (!g_mouth_follow || !g_ball.valid()) return;
    auto& st = pet_state();
    if (!entity_exists_seh(g_ball) || !pet_alive(st)) {
        g_mouth_follow = false;
        return;
    }
    Vector3 pos = natives::offset_from(st.ped, Vector3::make(0.05f, 0.35f, 0.45f));
    __try {
        natives::set_coords_no_offset(g_ball, pos);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logi("fetch: mouth-follow SET_ENTITY_COORDS faulted — stop follow");
        g_mouth_follow = false;
    }
}

bool attach_ball_to_mouth(Entity ball, Ped pet) { return place_ball_at_mouth(ball, pet); }

bool pick_next_valid_prop() {
    constexpr int nprops = (int)(sizeof(kBallProps) / sizeof(kBallProps[0]));
    for (; g_prop_try < nprops; g_prop_try++) {
        if (!g_prop_ok[g_prop_try]) continue;
        g_ball_model = kBallProps[g_prop_try].hash64;
        g_ball_model_name = kBallProps[g_prop_try].name;
        g_prop_try++;
        return true;
    }
    g_ball_model = 0;
    g_ball_model_name = nullptr;
    return false;
}

bool begin_prop_hand_spawn() {
    if (!g_validated) {
        logf("fetch: begin_prop_hand_spawn refused — validation incomplete");
        return false;
    }
    if (!g_ball_model && !pick_next_valid_prop()) {
        logf("fetch: no ball prop available");
        return false;
    }
    Ped player = natives::player_ped();
    if (!entity_exists_seh(player)) {
        logf("fetch: begin_prop_hand_spawn refused — no player ped");
        return false;
    }
    // Queue only — REQUEST_MODEL / CREATE_OBJECT run later in object_spawn_tick on this script thread.
    Vector3 pos = natives::coords(player);
    Vector3 hand = natives::offset_from(player, Vector3::make(0.3f, 0.2f, 0.4f));
    if (hand.x != 0.f || hand.y != 0.f || hand.z != 0.f) pos = hand;
    logf("fetch: path=prop_hand queue spawn %s 0x%016llX at (%.2f,%.2f,%.2f)",
         g_ball_model_name ? g_ball_model_name : "?", (unsigned long long)g_ball_model, pos.x, pos.y, pos.z);
    if (!object_spawn_request(g_ball_model, pos, g_ball_model_name)) {
        logf("fetch: object_spawn_request failed");
        return false;
    }
    g_phase = FetchPhase::SpawningHand;
    return true;
}

void on_hand_spawned(Entity ball) {
    Ped player = natives::player_ped();
    logi("fetch: hand spawn complete handle a=%016llX b=%016llX", (unsigned long long)ball.a,
         (unsigned long long)ball.b);
    if (!entity_exists_seh(ball)) {
        logi("fetch: hand spawn handle invalid — abort");
        g_phase = FetchPhase::Idle;
        return;
    }
    if (!entity_exists_seh(player)) {
        logi("fetch: player gone at hand spawn — delete ball");
        g_ball = ball;
        destroy_ball_entity();
        g_phase = FetchPhase::Idle;
        return;
    }
    g_ball = ball;
    __try {
        logi("fetch: before set_mission (hand ball)");
        natives::set_mission(ball);
        logi("fetch: before set_entity_visible (hand ball)");
        natives::set_entity_visible(ball, true);
        logi("fetch: before set_entity_has_gravity (hand ball)");
        natives::set_entity_has_gravity(ball, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logi("fetch: hand ball setup faulted");
    }
    if (!attach_ball_to_hand(ball, player)) {
        logi("fetch: hand place failed — deleting");
        destroy_ball_entity();
        g_phase = FetchPhase::Idle;
        return;
    }
    g_phase = FetchPhase::Holding;
    g_weapon_mode = false;
    logi("fetch: give ball (path=prop_hand model=%s)", g_ball_model_name ? g_ball_model_name : "?");
    overlay_toast(tr(pet_settings().lang_enum(), "status_fetch_ball"));
}

void do_throw_prop() {
    Ped player = natives::player_ped();
    if (!g_ball.valid()) return;
    g_hand_follow = false;
    g_mouth_follow = false;
    Vector3 dir = throw_dir_from_cam_or_player(player);
    // Normalize roughly.
    float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    if (len < 0.01f) {
        dir = Vector3::make(0.f, 1.f, 0.2f);
        len = 1.f;
    }
    dir.x /= len;
    dir.y /= len;
    dir.z /= len;
    Vector3 vel = Vector3::make(dir.x * kThrowSpeed, dir.y * kThrowSpeed, dir.z * kThrowSpeed + 2.5f);
    logi("fetch: before throw impulse");
    __try {
        // Ball was never ATTACH'd — skip DETACH; just unfreeze + impulse.
        natives::freeze_position(g_ball, false);
        natives::set_collision(g_ball, true, true);
        natives::set_entity_has_gravity(g_ball, true);
        natives::set_activate_object_physics_asap(g_ball, true);
        natives::set_entity_velocity(g_ball, vel);
        natives::apply_force_to_entity(g_ball, 1, Vector3::make(dir.x * 8.f, dir.y * 8.f, dir.z * 8.f + 2.f),
                                       Vector3::make(0, 0, 0), 0, false, false, true, false, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logi("fetch: throw faulted");
    }
    g_thrown_at = GetTickCount64();
    k_fetch_deadline = g_thrown_at + kFetchTimeoutMs;
    g_phase = FetchPhase::Thrown;
    g_logged_thrown = true;
    logi("fetch: thrown at (path=prop_hand) vel=(%.2f,%.2f,%.2f)", vel.x, vel.y, vel.z);
}

void start_pet_go() {
    auto& st = pet_state();
    if (!pet_alive(st) || !g_ball.valid()) return;
    // Never enter attack from fetch.
    if (st.mode == Mode::Attacking) {
        logf("fetch: skip go — pet attacking (will cancel)");
        return;
    }
    __try {
        natives::clear_tasks(st.ped, false);
        natives::set_blocking(st.ped, true);
        natives::task_go_to(st.ped, g_ball);
        natives::set_move_rate(st.ped, 1.15f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("fetch: TASK_GO_TO_ENTITY faulted — try coord");
        __try {
            natives::task_go_to_coord(st.ped, g_ball_pos, 3.f);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    st.mode = Mode::Fetching;
    st.status = tr(pet_settings().lang_enum(), "status_fetching");
    g_phase = FetchPhase::Going;
    g_last_go_task = GetTickCount64();
    logf("fetch: landed — pet going to ball");
    overlay_toast(st.status.c_str());
}

void pickup_ball() {
    auto& st = pet_state();
    logi("fetch: pet picked up");
    g_hand_follow = false;
    // Reposition near mouth via coords (no ATTACH).
    if (g_ball.valid() && !attach_ball_to_mouth(g_ball, st.ped)) {
        logi("fetch: mouth place failed — continue return without visual");
        g_mouth_follow = false;
    }
    __try {
        natives::clear_tasks(st.ped, false);
        natives::task_go_to(st.ped, natives::player_ped());
        natives::set_move_rate(st.ped, 1.1f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    st.mode = Mode::Fetching;
    st.status = tr(pet_settings().lang_enum(), "status_fetch_return");
    g_phase = FetchPhase::Returning;
    overlay_toast(st.status.c_str());
}

void complete_return() {
    Ped player = natives::player_ped();
    logi("fetch: returned");
    g_mouth_follow = false;
    if (g_ball.valid() && attach_ball_to_hand(g_ball, player)) {
        g_phase = FetchPhase::Holding;
        g_thrown_at = 0;
        k_fetch_deadline = 0;
        g_logged_thrown = false;
    } else {
        destroy_ball_entity();
        g_phase = FetchPhase::Idle;
    }
    auto& st = pet_state();
    if (pet_alive(st) && st.mode == Mode::Fetching) {
        pet_cmd_follow();
    }
    overlay_toast(tr(pet_settings().lang_enum(), "status_fetch_returned"));
}

bool update_ball_pos_from_projectile() {
    if (!g_weapon_hash) return false;
    Ped player = natives::player_ped();
    Vector3 pos{};
    bool ok = false;
    __try {
        ok = natives::get_coords_of_projectile_type_within_distance(player, g_weapon_hash, 80.f, &pos);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    if (ok) {
        g_ball_pos = pos;
        return true;
    }
    return false;
}

}  // namespace

void fetch_validate_models() {
    // World-ready must NOT slam all candidates — only kick off lazy validate (0 natives this call).
    start_lazy_validate();
}

void begin_give_after_ready() {
    auto& st = pet_state();
    Ped player = natives::player_ped();
    if (!entity_exists_seh(player)) {
        logi("fetch: no player ped");
        g_phase = FetchPhase::Idle;
        return;
    }
    if (!pet_alive(st)) {
        logi("fetch: refused — no live pet");
        overlay_toast(tr(pet_settings().lang_enum(), "status_fetch_need_pet"));
        g_phase = FetchPhase::Idle;
        return;
    }
    if (st.carried || st.in_vehicle || st.veh_hitch || st.veh_escort || st.mode == Mode::Attacking ||
        st.mode == Mode::EnteringVehicle || st.mode == Mode::Vehicle || st.mode == Mode::Carried) {
        logi("fetch: refused — pet busy mode=%d", (int)st.mode);
        g_phase = FetchPhase::Idle;
        return;
    }

    // Skip weapon_sports_* give — collection natives hard-crashed on RONIN (no post-world log).
    // Prop path: async CREATE_OBJECT (networked=false/scriptHost=true) + coords place (no ATTACH).
    logi("fetch: using prop_hand path (weapon give disabled — hard-crash risk)");
    g_weapon_mode = false;
    g_weapon_hash = 0;
    g_weapon_name = nullptr;
    if (!g_ball_model) {
        g_prop_try = 0;
        g_ball_model_name = nullptr;
        pick_next_valid_prop();
    }
    if (!begin_prop_hand_spawn()) {
        overlay_toast(tr(pet_settings().lang_enum(), "status_fetch_fail"));
        g_phase = FetchPhase::Idle;
    }
}

void fetch_cancel(const char* reason) {
    if (g_phase == FetchPhase::Idle && !g_give_after_validate) return;
    logf("fetch: cancel (%s) phase=%d", reason ? reason : "?", (int)g_phase);
    auto& st = pet_state();
    bool was_fetching = (st.mode == Mode::Fetching);
    reset_fetch_state();
    if (was_fetching && pet_alive(st)) pet_cmd_follow();
}

bool fetch_active() { return g_phase != FetchPhase::Idle; }

void fetch_cmd_give_or_throw() {
    // Hotkey/menu: flag only. Zero natives here (survives even if called off-tick).
    logi("fetch: request queued (flag)");
    g_req_toggle = true;
}

void process_fetch_request() {
    if (!g_req_toggle) return;
    g_req_toggle = false;

    ULONGLONG now = GetTickCount64();
    if (now - g_last_give_ms < kGiveDebounceMs) {
        logi("fetch: give ignored — debounce %llu ms",
             (unsigned long long)(kGiveDebounceMs - (now - g_last_give_ms)));
        return;
    }
    if (g_phase == FetchPhase::SpawningHand || g_phase == FetchPhase::Validating || g_give_after_validate) {
        logi("fetch: give ignored — pending phase=%d", (int)g_phase);
        return;
    }

    if (g_phase == FetchPhase::Holding) {
        g_last_give_ms = now;
        g_hand_follow = false;  // stop coords follow before throw impulse
        if (g_weapon_mode) {
            logi("fetch: weapon mode — throw with game controls; detecting projectile");
            g_thrown_at = now;
            k_fetch_deadline = g_thrown_at + kFetchTimeoutMs;
            g_phase = FetchPhase::Thrown;
            g_logged_thrown = true;
            logi("fetch: thrown at (weapon path — awaiting projectile)");
            return;
        }
        logi("fetch: throw prop requested");
        do_throw_prop();
        return;
    }
    if (g_phase != FetchPhase::Idle) {
        logi("fetch: busy phase=%d — ignore", (int)g_phase);
        return;
    }

    g_last_give_ms = now;
    if (!g_validated) {
        start_lazy_validate();
        g_give_after_validate = true;
        g_phase = FetchPhase::Validating;
        logi("fetch: give deferred until lazy validate completes");
        return;
    }
    begin_give_after_ready();
}

void fetch_tick() {
    process_fetch_request();

    // Always advance lazy validation a little when in progress (even if Idle).
    if (!g_validated && g_validate_started && g_phase != FetchPhase::Validating) {
        advance_validate_tick();
    }

    if (g_phase == FetchPhase::Validating) {
        if (advance_validate_tick()) {
            logi("fetch: validate done — continuing deferred give=%d", (int)g_give_after_validate);
            bool want = g_give_after_validate;
            g_give_after_validate = false;
            if (want) begin_give_after_ready();
            else g_phase = FetchPhase::Idle;
        }
        return;
    }

    if (g_phase == FetchPhase::Holding && g_hand_follow) tick_hand_follow();

    if (g_phase == FetchPhase::Idle) return;

    auto& st = pet_state();
    ULONGLONG now = GetTickCount64();

    // Hard cancel conditions.
    if (!pet_alive(st) || st.mode == Mode::Dismissed) {
        fetch_cancel("pet gone");
        return;
    }
    if (st.carried || st.mode == Mode::Carried) {
        fetch_cancel("carry");
        return;
    }
    if (st.in_vehicle || st.veh_hitch || st.veh_escort || st.mode == Mode::Vehicle ||
        st.mode == Mode::EnteringVehicle) {
        fetch_cancel("vehicle");
        return;
    }
    if (st.mode == Mode::Attacking) {
        fetch_cancel("attack");
        return;
    }
    if (k_fetch_deadline && now > k_fetch_deadline) {
        fetch_cancel("timeout 20s");
        return;
    }

    if (g_phase == FetchPhase::SpawningHand) {
        Entity out{};
        int r = object_spawn_tick(&out);
        if (r == 1) {
            on_hand_spawned(out);
        } else if (r < 0) {
            logf("fetch: hand prop spawn failed for %s — try next model",
                 g_ball_model_name ? g_ball_model_name : "?");
            g_ball_model = 0;
            g_ball_model_name = nullptr;
            if (!pick_next_valid_prop() || !begin_prop_hand_spawn()) {
                overlay_toast(tr(pet_settings().lang_enum(), "status_fetch_fail"));
                reset_fetch_state();
            }
        }
        return;
    }

    if (g_phase == FetchPhase::Holding) {
        // Weapon mode: detect player threw (projectile appears / weapon no longer current).
        if (g_weapon_mode) {
            Vector3 pos{};
            if (update_ball_pos_from_projectile()) {
                if (!g_logged_thrown) {
                    g_thrown_at = now;
                    k_fetch_deadline = now + kFetchTimeoutMs;
                    g_logged_thrown = true;
                    logf("fetch: thrown at (projectile detected)");
                }
                g_phase = FetchPhase::Thrown;
            }
        }
        return;
    }

    if (g_phase == FetchPhase::Thrown) {
        bool have_pos = false;
        float speed = 999.f;
        if (g_weapon_mode) {
            have_pos = update_ball_pos_from_projectile();
            // No entity speed for projectiles — use time grace.
            if (have_pos && now - g_thrown_at >= kLandGraceMs) {
                logf("fetch: landed (projectile grace)");
                g_phase = FetchPhase::Landed;
                // Spawn a prop at projectile coords for the pet to "pick up".
                if (!g_ball.valid() && g_ball_model) {
                    object_spawn_request(g_ball_model, g_ball_pos, "fetch_landed");
                    // Stay in Landed; we'll attach when spawn completes via Going path using coords.
                }
            }
        } else if (g_ball.valid()) {
            __try {
                if (natives::does_exist(g_ball)) {
                    g_ball_pos = natives::coords(g_ball);
                    have_pos = true;
                    speed = natives::get_entity_speed(g_ball);
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                have_pos = false;
            }
            if (have_pos && (speed < kLandSpeed || now - g_thrown_at >= kLandGraceMs)) {
                logf("fetch: landed speed=%.3f after %llu ms", speed, (unsigned long long)(now - g_thrown_at));
                g_phase = FetchPhase::Landed;
            }
        } else {
            fetch_cancel("ball lost");
            return;
        }
        return;
    }

    if (g_phase == FetchPhase::Landed) {
        // If we queued a landed prop for weapon path, wait for it.
        if (object_spawn_busy()) {
            Entity out{};
            int r = object_spawn_tick(&out);
            if (r == 1) {
                g_ball = out;
                __try {
                    natives::set_mission(out);
                    natives::freeze_position(out, true);
                    natives::set_collision(out, false, true);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                }
            } else if (r < 0) {
                logf("fetch: landed prop spawn failed — go to coord only");
            }
        }
        start_pet_go();
        return;
    }

    if (g_phase == FetchPhase::Going) {
        if (!g_ball.valid() && g_weapon_mode) {
            update_ball_pos_from_projectile();
        } else if (g_ball.valid()) {
            __try {
                if (natives::does_exist(g_ball)) g_ball_pos = natives::coords(g_ball);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
        Vector3 pet_pos = natives::coords(st.ped);
        float d = dist3(pet_pos, g_ball_pos);
        if (now - g_last_go_task > 2500) {
            __try {
                if (g_ball.valid() && natives::does_exist(g_ball))
                    natives::task_go_to(st.ped, g_ball);
                else
                    natives::task_go_to_coord(st.ped, g_ball_pos, 3.f);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
            g_last_go_task = now;
        }
        if (d <= kPickupDist) {
            if (!g_ball.valid()) {
                // Coord-only pickup: spawn mouth visual.
                if (g_ball_model && !object_spawn_busy()) {
                    object_spawn_request(g_ball_model, pet_pos, "fetch_mouth");
                    g_phase = FetchPhase::SpawningMouth;
                    return;
                }
            }
            pickup_ball();
        }
        return;
    }

    if (g_phase == FetchPhase::SpawningMouth) {
        Entity out{};
        int r = object_spawn_tick(&out);
        if (r == 1) {
            g_ball = out;
            pickup_ball();
        } else if (r < 0) {
            logf("fetch: mouth prop spawn failed — return without ball visual");
            g_phase = FetchPhase::Returning;
            __try {
                natives::task_go_to(st.ped, natives::player_ped());
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
        return;
    }

    if (g_phase == FetchPhase::Returning) {
        if (g_mouth_follow) tick_mouth_follow();
        Ped player = natives::player_ped();
        float d = dist3(natives::coords(st.ped), natives::coords(player));
        if (now - g_last_go_task > 2500) {
            __try {
                natives::task_go_to(st.ped, player);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
            g_last_go_task = now;
        }
        if (d <= kReturnDist) complete_return();
        return;
    }
}

}  // namespace cp
