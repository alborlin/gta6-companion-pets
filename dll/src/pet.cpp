#include "cp_pet.h"
#include "cp_breeds.h"
#include "cp_config.h"
#include "cp_drugs.h"
#include "cp_whistle.h"
#include "cp_i18n.h"
#include "cp_log.h"
#include "cp_looks.h"
#include "cp_natives.h"
#include "cp_overlay.h"
#include "cp_spawn.h"
#include "cp_watch.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
#include <cmath>
#include <cstdio>
#include <windows.h>

namespace cp {
void stand_now();
void player_called_off();  // every order but attack; defined with the targeting code
void end_play(const char* why);
void drop_toy();
void play_settle();

namespace {

PetState g_st;
Settings g_set;
bool g_dirty = false;
float g_teleport_distance = 50.f;
float g_roam_radius = 8.f;
float g_roam_wait_s = 8.f;
constexpr ULONGLONG kRoamRefreshMs = 45000;    // re-issue the wander task this often (plus RoamWait)
constexpr ULONGLONG kRoamStrayRetryMs = 15000; // min gap between stray corrections (walk-back time)
std::wstring g_data_dir;

// Scarlett 1.0.2.1 dog fallbacks (models.tsv present). Tried in order after primary breed.
constexpr uint64_t kDogFallbacks[] = {
    natives::MODEL_CMP_CHOP_M_00,  // cmp_chop_m_00 — companion Chop
    0x1CFE14F55D98CE23ull,         // crm_dog_shepherdgerman_m_00
    0x90672F82474E460Full,         // crm_dog_retrieverlabrador_m_00
    0x9358E3A84ADD3C63ull,         // crm_dog_malinoisbelgian_m_00
    0x3CD15BC7AE86F886ull,         // crm_dog_rottweiler_m_00
    0xDD858E36C43748F1ull,         // crm_dog_boxer_m_00
    0xDBBA7C3D07B76953ull,         // crm_dog_collieborder_m_00
};
constexpr const char* kDogFallbackLabels[] = {
    "cmp_chop_m_00",
    "crm_dog_shepherdgerman_m_00",
    "crm_dog_retrieverlabrador_m_00",
    "crm_dog_malinoisbelgian_m_00",
    "crm_dog_rottweiler_m_00",
    "crm_dog_boxer_m_00",
    "crm_dog_collieborder_m_00",
};

constexpr ULONGLONG kEnterTimeoutMs = 6000;
constexpr ULONGLONG kFarStuckMs = 4000;
constexpr ULONGLONG kAttackTimeoutMs = 45000;
constexpr ULONGLONG kAttackReissueMs = 2000;
constexpr ULONGLONG kVehAttemptCooldownMs = 2500;
constexpr ULONGLONG kOpCooldownMs = 1500;          // after spawn OK before dismiss; after gone before summon
constexpr ULONGLONG kDismissGoneTimeoutMs = 3000;  // max wait for DOES_ENTITY_EXIST=false
constexpr int kDismissGoneConfirmFrames = 5;       // don't trust EXISTS=0 on the delete frame
constexpr int kDismissDeleteDelayFrames = 1;       // clear_tasks/mission now; DELETE next tick
constexpr int kVehMaxAttempts = 4;
constexpr float kEnterTaskMaxDist = 8.f;
constexpr float kAttackAcquireRange = 28.f;
constexpr int32_t kBoneSpine3 = 24818;  // chest-ish
constexpr int32_t kBoneRHand = 57005;

// Global pet operation lock. Rapid summon/dismiss was crashing by overlapping ops on a reused
// entity `a` with a new `b` while the previous async CREATE_PED task was still alive.
enum class PetOp { Idle, Spawning, Ready, Dismissing, Cooldown };

int g_fallback_idx = -1;
bool g_want_human = false;
Vector3 g_spawn_pos{};
float g_spawn_heading = 0;
PetOp g_op = PetOp::Idle;
Ped g_dismiss_watch{};
ULONGLONG g_dismiss_started = 0;
int g_dismiss_frames = 0;
bool g_dismiss_deleted = false;
int g_dismiss_gone_streak = 0;
ULONGLONG g_cooldown_until = 0;
ULONGLONG g_ready_at = 0;  // Ready entered; dismiss blocked for kOpCooldownMs
int32_t g_hold_dict = 0;
bool g_hold_dict_tried = false;
ULONGLONG g_last_attack_dps = 0;
bool g_attack_armed = false;
float g_chase_best = 0.f;         // closest the pet got in this chase leg, and when
ULONGLONG g_chase_since = 0;
ULONGLONG g_last_befriend = 0;
bool g_auto_backoff = false;  // set by the owner-safety reset: AutoDefend waits before it starts again
int g_sit_pose = -1;          // the one being tried or in use; -1 = not sitting
bool g_play = false;          // play mode (Numpad 5)
bool g_play_walking = false;  // on the way back to the player, without a toy
ULONGLONG g_drop_at = 0;       // g_script_ms when the pet last let go of a toy
int g_drop_calms = 0;
int g_ride_misses = 0;        // times in a row that it did not sit where it should
int g_ride_total = 0;         // the same for this whole ride
Vector3 g_ride_point{};       // where a pose in a vehicle holds the pet, in the vehicle's space
Entity g_ride_spot{};         // the scenario point there, attached to the vehicle
int g_ride_loose = 0;         // times the pose broke the attachment since it was started
bool g_ride_free = false;     // only the pose holds it
bool g_ride_told = false;     // logged that it sits
bool g_ride_sat_well = false; // sat where it should at least once in this ride
int g_ride_good = 0;          // checks in a row that it sat right
void drop_ride_spot();
bool g_sniffing = false;      // busy with drugs it has found
enum class Bed { None, Going, Asleep };
Bed g_bed = Bed::None;         // see tick_bed()
int g_ride_check = 0;         // step of tick_ride(), 0 = nothing to do
ULONGLONG g_ride_check_at = 0;
Ped g_look_for{};           // the pet whose look was taken care of
bool g_excited = false;
int g_excited_stage = 0;       // 0 getting up, 1 turning to the player, 2 excited
ULONGLONG g_excited_at = 0, g_excited_wish = 0;
bool g_fetch_sent = false;     // the pet has been sent after the toy
constexpr int kTaskInPose = 113;  // runs in every pose (scenario), also while it waits to get to its place
constexpr int kTaskPosing = 163;  // runs once it really takes the pose, 1 to 2 s later
ULONGLONG g_getup_at = 0;      // the pet was told to get up then and has not been checked yet
enum class Fetch { None, Chase, Return };
Fetch g_fetch = Fetch::None;
Entity g_toy{};               // the toy last in the player's hand, then the thrown one
bool g_home_roam = false;      // roaming because of a home, not because of an order
// Inside the house: the interior the player was in when the home roam began (0 = none, roams freely), where the pet was
// last seen in it, and how much of RoamRadius it roams in: less each time it found its way out.
int32_t g_home_inside = 0;
Vector3 g_home_last_in{};
float g_home_scale = 1.f;
ULONGLONG g_home_out_since = 0;
ULONGLONG g_home_back_at = 0;  // walking back in since then, 0 = not
bool g_home_declined = false;  // the player gave another order at this home: leave it at that until he goes
ULONGLONG g_aboard_at = 0;     // g_script_ms when the player was last in the pet's vehicle or on its deck

void apply_follow();  // forward — used by owner-safety guard
void sit_down();
void set_wait_status();
void clear_attack_state();  // forward — used by clear_pet_runtime_refs before definition

constexpr int kOrphanCap = 8;
Ped g_orphans[kOrphanCap]{};
int g_orphan_n = 0;

float dist3(Vector3 a, Vector3 b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

void orphan_push(Ped p) {
    if (!p.valid()) return;
    if (g_orphan_n < kOrphanCap) {
        g_orphans[g_orphan_n++] = p;
        return;
    }
    __try {
        natives::delete_entity(p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void orphan_cleanup() {
    for (int i = 0; i < g_orphan_n; i++) {
        Ped& p = g_orphans[i];
        if (!p.valid()) continue;
        __try {
            if (natives::does_exist(p)) {
                logf("pet cleanup: deleting orphan ped a=%016llX b=%016llX", (unsigned long long)p.a,
                     (unsigned long long)p.b);
                natives::delete_entity(p);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            logf("pet cleanup: orphan delete faulted");
        }
        p = {};
    }
    g_orphan_n = 0;
}

void set_wait_status() {
    g_st.status = tr(g_set.lang_enum(), "status_wait");
}

bool ops_locked() { return g_op != PetOp::Idle && g_op != PetOp::Ready; }

bool can_summon_now() { return g_op == PetOp::Idle && !spawn_busy(); }

bool can_dismiss_now() {
    if (g_op != PetOp::Ready) return false;
    return GetTickCount64() >= g_ready_at + kOpCooldownMs;
}

bool alive() {
    if (!g_st.ped.valid()) return false;
    bool exists = false, dead = true;
    __try {
        exists = natives::does_exist(g_st.ped);
        if (exists) dead = natives::is_dead(g_st.ped);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return exists && !dead;
}

void clear_pet_runtime_refs(const char* why) {
    g_ride_misses = g_ride_total = 0;
    g_ride_sat_well = false;
    drop_ride_spot();
    drop_toy();  // while g_st.ped is still known
    g_play = false;
    g_fetch = Fetch::None;
    g_toy = {};
    g_sit_pose = -1;
    // Drop every reference to the current ped BEFORE any delete native.
    logi("pet: clear refs (%s) ped a=%016llX b=%016llX", why ? why : "?",
         (unsigned long long)g_st.ped.a, (unsigned long long)g_st.ped.b);
    if (g_st.carried) {
        g_st.carried = false;  // do not put_down / follow — entity is going away
    }
    natives::blip_remove(g_st.blip);
    g_st.blip = 0;
    g_st.in_vehicle = false;
    g_st.veh_hitch = false;
    g_st.veh_escort = false;
    g_st.veh_attempts = 0;
    g_st.veh_seat = -1;
    g_st.veh = {};
    clear_attack_state();
    g_last_befriend = 0;
}

// Hold mode (police-dog style): the target is kept alive (see hold_protect_tick) so the
// game's own dog combat can take it down and keep it there without killing it. Released when the
// player aims at it (to finish it), when the pet is called off, or on any attack reset.
bool same_entity(Entity a, Entity b);  // defined below
Entity g_hold_target{};
bool g_hold_active = false;
bool g_hold_protected = false;    // the target is invincible right now (only during the game's own pin)
bool g_hold_softened = false;     // HoldFastPin has been applied to this target
bool g_hold_player_shoots = false; // the player aimed at the target before a pin: those hits count, no floor, no free first pin
bool g_hold_floor_bad = false;    // topping up health failed once: don't keep trying this attack
ULONGLONG g_hold_pin_seen = 0;    // last time the pet was seen grappling the target
bool g_hold_protect_bad = false;  // making it invincible failed: same
int g_hold_floor = 50;            // kHoldFloor, or the target's own health if it started lower
bool g_lethal = false;            // Numpad -: every pin is a finisher. Off again at each game start
bool g_hold_spare = true;         // what the rules say apart from g_lethal; see hold_spares()
bool hold_spares();  // decided as each pin starts: protect the target, or let the pin kill it
int g_hold_pins = 0;              // pins on this target since the pet was sent
constexpr int kHoldFloor = 50;    // bites stop counting below this; the first recorded pin came at 51 of 150
constexpr ULONGLONG kHoldReleaseMs = 3000;   // and this long after being called off in the middle of one
constexpr ULONGLONG kHoldPinGraceMs = 2000;  // stay protected this long after a pin: the kill comes as it ends
bool g_hold_attack = false;       // this attack started as a hold: never add scripted damage to it
ULONGLONG g_force_close_since = 0;  // g_script_ms since when an order was due but the pet was too close
int g_force_tries = 0;              // since the last pin that held
ULONGLONG g_force_at = 0;           // g_script_ms of the last order
ULONGLONG g_hold_pin_start = 0;     // of the current pin
ULONGLONG g_force_next = 0;         // no order before this
constexpr ULONGLONG kRealPinMs = 1000;  // a grab that lets go sooner did not take; real ones last 4.8 s
Entity g_pin_target{};            // target the pet knocked down (TASK_KNOCKED_OUT); stood back up on release
Vector3 g_pin_pos{};
Entity g_hold_pending{};          // still invincible, to be released from pet_tick: delayed, or the release failed
ULONGLONG g_hold_pending_due = 0; // not before this g_script_ms; 0 = at once
ULONGLONG g_script_ms = 0;        // time the game's scripts really ran: stands still while the game is paused
ULONGLONG g_hold_last_log = 0;
bool g_hold_aim_armed = false;    // aim-to-finish only counts once the player stopped aiming at the target
ULONGLONG g_hold_not_aiming_since = 0;  // debounce: aim must leave the target for a moment to arm

// True when the target is no longer protected (unprotected now, or gone).
bool hold_unprotect(Entity t) {
    __try {
        bool exists = natives::does_exist(t);
        if (native_last_fault() != 0) return false;
        if (!exists) return true;
        natives::set_invincible(t, false);
        return native_last_fault() == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void hold_retry_pending(bool force = false) {
    if (!g_hold_pending.valid()) return;
    if (!force && g_hold_pending_due) {
        // The kill comes just after the grab ends, so the countdown starts over for as long as it is held.
        if (natives::does_exist(g_hold_pending) &&
            (natives::call_entity_raw(natives::GET_PED_IS_BEING_GRAPPLED, g_hold_pending) & 0xff) != 0)
            g_hold_pending_due = g_script_ms + kHoldReleaseMs;
        if (g_script_ms < g_hold_pending_due) return;
    }
    if (hold_unprotect(g_hold_pending)) {
        logf("hold: pending release done");
        g_hold_pending = {};
    }
}

Entity g_pin_pending{};  // a stand-up that did not go through; retried from pet_tick

// True when the ped is no longer knocked out by us (tasks cleared, or gone).
// Immediate clear: a permanent knock-out may not end with a normal CLEAR_PED_TASKS.
bool pin_unpin(Entity t) {
    __try {
        bool exists = natives::does_exist(t);
        if (native_last_fault() != 0) return false;
        if (!exists) return true;
        natives::clear_tasks(t, true);
        return native_last_fault() == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void pin_retry_pending() {
    if (g_pin_pending.valid() && pin_unpin(g_pin_pending)) {
        logf("pin: pending release done");
        g_pin_pending = {};
    }
}

// Let a pinned target get back up (clearing a dead ped's tasks is harmless).
void pin_release(const char* why) {
    if (!g_pin_target.valid()) return;
    Entity t = g_pin_target;
    g_pin_target = {};
    if (pin_unpin(t)) {
        logf("pin: released (%s)", why);
    } else {
        logf("pin: release did not go through (%s) - will retry", why);
        if (g_pin_pending.valid() && !same_entity(g_pin_pending, t)) pin_retry_pending();
        g_pin_pending = t;
    }
}

// Takedown: once the pet reaches a held target, knock it down and keep it there.
void pin_tick(Entity t, float d) {
    if (g_pin_target.valid()) {
        // Moved off the pin spot (got up, or the body slid): stand it up properly and allow a
        // new takedown when the pet catches it again. Ignore a failed coords read (zero vector).
        Vector3 c = natives::coords(t);
        if (native_last_fault() == 0 && dist3(c, g_pin_pos) > 2.5f) pin_release("moved off pin spot");
        return;
    }
    if (d > 1.6f || !config_get().hold_takedown) return;
    __try {
        natives::task_knocked_out(t, true);
        uint32_t f = native_last_fault();
        if (f == 0) {
            g_pin_target = t;
            g_pin_pos = natives::coords(t);
            if (g_pin_pending.valid() && same_entity(g_pin_pending, t)) g_pin_pending = {};  // re-pinned
        }
        logf("pin: takedown ok=%d fault=%u dist=%.2f", (int)(f == 0), f, d);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("pin: takedown faulted");
    }
}

// The game kills a pinned ped shortly after the grab ends, so calling the pet off mid-pin keeps the target
// protected for a moment.
void hold_release(const char* why) {
    if (!g_hold_active) return;
    g_hold_active = false;
    Entity t = g_hold_target;
    g_hold_target = {};
    if (!g_hold_protected) {
        logf("hold: released (%s)", why);
        return;
    }
    g_hold_protected = false;
    logf("hold: released (%s), protection ends in %d ms", why, (int)kHoldReleaseMs);
    if (g_hold_pending.valid() && !same_entity(g_hold_pending, t)) hold_retry_pending(true);
    g_hold_pending = t;
    g_hold_pending_due = g_script_ms + kHoldReleaseMs;
}

void hold_begin(Entity t) {
    hold_release("new target");
    if (!config_get().attack_hold) return;
    g_hold_attack = true;
    g_hold_target = t;
    g_hold_active = true;
    g_hold_protected = false;
    g_hold_floor_bad = false;
    g_hold_player_shoots = false;
    g_hold_softened = false;
    g_hold_protect_bad = false;
    g_hold_pins = 0;
    g_force_tries = 0;
    g_force_at = 0;
    g_force_next = 0;
    g_force_close_since = 0;
    const int kill_below = config_get().hold_kill_below;
    g_hold_floor = kill_below > 0 ? kill_below : kHoldFloor;
    const int hp = natives::get_entity_health(t);
    if (hp > 0 && hp < g_hold_floor) g_hold_floor = hp;  // never heal someone who was already worse off
    g_hold_pin_seen = 0;
    g_hold_last_log = 0;
    g_hold_aim_armed = false;  // the attack may have been ordered while aiming at it
    g_hold_not_aiming_since = 0;
    logf("hold: target taken, health=%d floor=%d", hp, g_hold_floor);
}

// Keeps a held target alive without getting in the way of the game's own takedown (the pet pins people from
// its normal melee AI, see the watcher recordings). Biting counts down to kHoldFloor; from the moment the pet
// grapples the target until shortly after, it is invincible, because the pin otherwise ends in a kill.
// HoldForcePin. Below half health the AI picks the pin for only about one attack in five, so order it. An order can
// miss (the target moves) and then the pet stands idle, so try again quickly until a pin really holds. After a pin
// the pet fights on its own for a while, then goes for the next one: standing targets kick it to a standstill.
// Distance decides: of the orders given from 2.2-2.6 m 24 of 31 landed, from closer 1 of 7 (the pet bites instead).
constexpr float kForceFar = 2.6f, kForceNear = 2.15f;
constexpr ULONGLONG kForceTooCloseMs = 6000;  // never that far away for this long: order anyway
constexpr ULONGLONG kForceTryMs = 1500;       // an order either grabs within this or has missed
constexpr ULONGLONG kForceFightMs = 1500;     // after a miss: fight normally this long before the next order
constexpr int kForceSeries = 6;               // after this many misses in a row...
constexpr ULONGLONG kForceRestMs = 10000;     // ...leave it to the AI for a while
constexpr ULONGLONG kForceRefusedMs = 1000;   // the order could not be given (ped not active)
constexpr ULONGLONG kForceAfterPinMs = 5000;  // from the real end of a pin
constexpr ULONGLONG kGrabLostMs = 250;        // the grapple flags may flicker for a tick

bool hold_forcing(ULONGLONG now) { return g_hold_active && g_force_at && now - g_force_at < kForceTryMs; }

void hold_force_tick(Entity t, float d, ULONGLONG now) {
    if (!config_get().hold_force_pin || g_hold_pin_seen || !g_hold_softened) return;
    if (d > kForceFar || hold_forcing(now) || now < g_force_next) {
        g_force_close_since = 0;
        return;
    }
    if (d < kForceNear) {
        if (!g_force_close_since) g_force_close_since = now;
        if (now - g_force_close_since < kForceTooCloseMs) return;
    }
    if (natives::in_any_vehicle(t) || natives::is_ragdoll(t)) return;
    auto flag = [](uint64_t id, Entity e) { return (natives::call_entity_raw(id, e) & 0xff) != 0; };
    if (flag(natives::GET_PED_IS_GRAPPLING, g_st.ped) || flag(natives::GET_PED_IS_BEING_GRAPPLED, t)) return;
    g_force_at = now;
    g_force_close_since = 0;
    logi("force: try %d at %.2f m, pet health=%d", g_force_tries + 1, d,
         natives::get_entity_health(g_st.ped));  // written before the call, in case it is the last line
    if (!natives::task_grapple(g_st.ped, t)) {
        g_force_at = 0;
        g_force_next = now + kForceRefusedMs;
        logf("force: order not given");
        return;
    }
    const bool rest = ++g_force_tries % kForceSeries == 0;
    g_force_next = now + kForceTryMs + (rest ? kForceRestMs : kForceFightMs);
}

bool hold_spares() { return g_hold_spare && !g_lethal; }

void hold_drop_protection(Entity t) {
    if (!g_hold_protected) return;
    g_hold_protected = false;
    if (hold_unprotect(t)) return;
    if (g_hold_pending.valid() && !same_entity(g_hold_pending, t)) hold_retry_pending(true);
    g_hold_pending = t;  // failed: retried from pet_tick
    g_hold_pending_due = 0;
}

void hold_protect_tick(Entity t, float d, ULONGLONG now) {
    // All four recorded NPC pins came with the target under half health (71, 71, 51, 51 of 150), none above.
    if (!g_hold_softened && d <= 3.f) {
        g_hold_softened = true;
        const int max = natives::get_entity_max_health(t), hp = natives::get_entity_health(t);
        const int want = std::max(std::min(max, hp) * 45 / 100, g_hold_floor + 10);
        if (config_get().hold_fast_pin && max > 0 && hp > want) {
            natives::set_entity_health(t, want);
            logf("hold: fast pin, health %d -> %d of %d", hp, natives::get_entity_health(t), max);
        }
    }
    // Ask the target, not the pet: the pet's own flag is also set for another victim and lags behind.
    const bool pinning = (natives::call_entity_raw(natives::GET_PED_IS_BEING_GRAPPLED, t) & 0xff) != 0 &&
                         same_entity(natives::call_entity_entity(natives::GET_PED_GRAPPLER, t), g_st.ped);
    if (pinning) {
        if (!g_hold_pin_seen) {
            ++g_hold_pins;
            const int hp = natives::get_entity_health(t), kill_below = config_get().hold_kill_below;
            // The first pin spares anyone who started at the threshold or above, even if a bite in this very
            // tick took them below it. An unreadable health (0) is never a reason to kill.
            const bool first_owed = g_hold_pins == 1 && g_hold_floor >= kill_below && !g_hold_player_shoots;
            g_hold_spare = kill_below <= 0 || first_owed || hp <= 0 || hp >= kill_below;
            if (hold_spares() && hp > 0 && hp < g_hold_floor && first_owed) natives::set_entity_health(t, g_hold_floor);
            g_hold_pin_start = now;
            g_hold_aim_armed = false;  // already aiming when the pet grabs it is not "finish it": aim anew
            g_hold_not_aiming_since = 0;
            if (hold_forcing(now))
                logf("force: grab %llu ms after the order", (unsigned long long)(now - g_force_at));
            logf("hold: PIN %d started, health=%d - %s", g_hold_pins, hp, hold_spares() ? "spared" : "finisher");
        }
        g_hold_pin_seen = now;
    }
    if (pinning && !hold_spares()) {  // decided every tick, so the Numpad - switch works in the middle of a pin
        hold_drop_protection(t);
        if (same_entity(g_hold_pending, t)) g_hold_pending_due = 0;  // left over from an earlier call-off
    }
    if (pinning && hold_spares() && !g_hold_protected && !g_hold_protect_bad) {
        natives::set_invincible(t, true);
        g_hold_protected = native_last_fault() == 0;
        g_hold_protect_bad = !g_hold_protected;
        if (g_hold_protected && g_hold_pending.valid() && same_entity(g_hold_pending, t)) g_hold_pending = {};
        logf("hold: protected for the pin ok=%d", (int)g_hold_protected);
    } else if (!pinning && g_hold_pin_seen && g_hold_pin_seen - g_hold_pin_start < kRealPinMs &&
               now - g_hold_pin_seen > kGrabLostMs) {
        logf("hold: pin %d did not take (%llu ms)", g_hold_pins, (unsigned long long)(g_hold_pin_seen - g_hold_pin_start));
        --g_hold_pins;
        g_hold_pin_seen = 0;
        if (g_force_at && hold_forcing(now)) {  // our order: its try is over, fight on and order again soon
            g_force_at = now > kForceTryMs ? now - kForceTryMs : 1;
            g_force_next = std::min(g_force_next, now + kForceFightMs);
        }
        hold_drop_protection(t);
    } else if (g_hold_pin_seen && now - g_hold_pin_seen > kHoldPinGraceMs) {
        g_force_next = g_hold_pin_seen + kForceAfterPinMs;
        g_hold_pin_seen = 0;
        g_force_tries = 0;
        g_force_at = 0;
        hold_drop_protection(t);
        logf("hold: pin over, health=%d - pet may pin again", natives::get_entity_health(t));
    }
    // The send's first pin must be one the target can survive, so bites stop at the floor until then. After it
    // they count in full and a later pin can finish the target (HoldKillBelow=0 keeps the floor for good).
    if (g_lethal || g_hold_protected || g_hold_floor_bad || g_hold_player_shoots || g_hold_pin_seen) return;
    if (g_hold_pins > 0 && config_get().hold_kill_below > 0) return;
    int hp = natives::get_entity_health(t);
    if (hp <= 0 || hp >= g_hold_floor) return;  // 0: dead or unreadable
    natives::set_entity_health(t, g_hold_floor);
    if (native_last_fault() != 0 || natives::get_entity_health(t) < g_hold_floor) {
        g_hold_floor_bad = true;
        logf("hold: could not top up health (%d) - left alone for this attack", hp);
    }
}

// A normal CLEAR_PED_TASKS does not stop a pin: the pet keeps the target down and the game finishes it.
void break_pin(Ped ped) {
    if (!ped.valid() || !natives::does_exist(ped) || !natives::ped_simulated(ped)) return;
    if ((natives::call_entity_raw(natives::GET_PED_IS_GRAPPLING, ped) & 0xff) == 0) return;
    natives::clear_tasks(ped, true);
    logf("hold: pet pulled off the target, still grappling=%d",
         (int)(natives::call_entity_raw(natives::GET_PED_IS_GRAPPLING, ped) & 0xff));
}

void clear_attack_state() {
    hold_release("attack reset");
    break_pin(g_st.ped);  // in any mode: a pet that was not sent (any more) has no business pinning anyone
    pin_release("attack reset");
    g_hold_attack = false;
    g_st.attack_target = {};
    g_st.attack_since = 0;
    g_st.last_attack_task = 0;
    g_last_attack_dps = 0;
    g_attack_armed = false;
}

bool same_entity(Entity a, Entity b) { return a.valid() && b.valid() && a.a == b.a && a.b == b.b; }

void link_friend_groups(uint32_t a, uint32_t b) {
    // 0 = Companion, 1 = Respect — both directions.
    natives::set_rel_between(0, a, b);
    natives::set_rel_between(0, b, a);
    natives::set_rel_between(1, a, b);
    natives::set_rel_between(1, b, a);
}

void restore_safe_combat_defaults(Ped ped) {
    __try {
        natives::set_ped_combat_ability(ped, 0);
        natives::set_ped_combat_attributes(ped, 5, false);   // AlwaysFight off
        natives::set_ped_combat_attributes(ped, 46, false);  // fight armed off
        natives::set_ped_combat_attributes(ped, 1, false);   // use cover off
        natives::clear_ped_combat_group(ped);
        natives::set_ai_melee_weapon_damage_modifier(1.f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("pet: restore_safe_combat faulted");
    }
    g_attack_armed = false;
}

void befriend_owner(Ped ped) {
    if (!ped.valid()) return;
    Ped player = natives::player_ped();
    if (!player.valid()) return;
    int idx = natives::player_index();
    __try {
        natives::set_blocking(ped, true);
        natives::set_rel_group(ped, natives::REL_COMPANION);
        natives::set_rel_group_default(ped, natives::REL_COMPANION);
        uint32_t player_rel = natives::get_rel_group(player);
        if (!player_rel) player_rel = natives::REL_PLAYER;
        link_friend_groups(natives::REL_COMPANION, natives::REL_PLAYER);
        if (player_rel != natives::REL_PLAYER) link_friend_groups(natives::REL_COMPANION, player_rel);

        int group = natives::get_player_group(idx);
        if (group != 0) natives::set_ped_as_group_member(ped, group);
        natives::set_ped_owns_animal(player, ped, 0);
        natives::set_can_attack_friendly(ped, false, false);
        natives::set_ped_can_be_targetted_by_player(ped, idx, false);
        natives::set_ped_can_be_targetted(ped, false);
        natives::set_damage_from_group(player, false, natives::REL_COMPANION);  // its bites do the player no harm
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("pet: befriend_owner faulted");
    }
    g_last_befriend = GetTickCount64();
}

bool pet_targeting_owner(Entity* out_target) {
    if (out_target) *out_target = {};
    Ped player = natives::player_ped();
    if (!alive() || !player.valid()) return false;
    if (!natives::ped_simulated(g_st.ped)) return false;  // the target natives crash on a ped being streamed out
    Vehicle pveh{};
    __try {
        if (natives::in_any_vehicle(player)) pveh = natives::vehicle_using(player);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        pveh = {};
    }

    Entity cur{};
    Ped melee{};
    bool in_combat_player = false;
    bool threat = false;
    __try {
        in_combat_player = natives::is_ped_in_combat(g_st.ped, player);
        cur = natives::get_current_target_for_ped(g_st.ped);
        melee = natives::get_melee_target_for_ped(g_st.ped);
        threat = natives::is_ped_responding_to_threat(g_st.ped);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }

    auto hits_owner = [&](Entity t) {
        if (!t.valid()) return false;
        if (same_entity(t, player)) return true;
        if (pveh.valid() && same_entity(t, pveh)) return true;
        return false;
    };

    // IS_PED_IN_COMBAT can say yes without looking at who, so during an ordered attack only real targets count:
    // otherwise this cancels the player's own attacks.
    if (in_combat_player && g_st.mode == Mode::Attacking && !hits_owner(cur) && !hits_owner(melee)) {
        static ULONGLONG logged = 0;
        if (GetTickCount64() - logged > 10000) {
            logged = GetTickCount64();
            logf("guard: IS_PED_IN_COMBAT says owner, but the pet's target is someone else - ignored");
        }
        in_combat_player = false;
    }
    if (in_combat_player || hits_owner(cur) || hits_owner(melee)) {
        if (out_target) {
            if (hits_owner(cur)) *out_target = cur;
            else if (hits_owner(melee)) *out_target = melee;
            else *out_target = player;
        }
        return true;
    }
    // Ambient wildlife threat without a clear target still needs a reset when near the player.
    if (threat && g_st.mode != Mode::Attacking) {
        float d = dist3(natives::coords(g_st.ped), natives::coords(player));
        if (d < 8.f) {
            if (out_target) *out_target = player;
            return true;
        }
    }
    return false;
}

void guard_owner_safety() {
    if (!alive()) return;
    // While intentionally attacking a non-owner target, skip ambient threat resets.
    if (g_st.mode == Mode::Attacking) {
        Ped player = natives::player_ped();
        if (player.valid() && same_entity(g_st.attack_target, player)) {
            logf("guard: pet targeted owner — reset (ordered at the player, hit by the player=%d)", (int)natives::damaged_by(g_st.ped, player));
            g_auto_backoff = true;
            natives::clear_tasks(g_st.ped, true);
            clear_attack_state();
            befriend_owner(g_st.ped);
            restore_safe_combat_defaults(g_st.ped);
            apply_follow();
        } else {
            Entity bad{};
            // For a moment the game can name the owner as the target in the middle of an ordered attack (seen right
            // after a tackle order). Only a pet that keeps it up is pulled off.
            static ULONGLONG since = 0, last_seen = 0;
            static Entity since_for{};
            if (g_script_ms - last_seen > 500) since = 0;  // left over from an earlier attack
            last_seen = g_script_ms;
            const bool on_owner = pet_targeting_owner(&bad);
            if (!on_owner) {
                since = 0;
            } else if (!since || !same_entity(since_for, g_st.attack_target)) {
                since = g_script_ms;
                since_for = g_st.attack_target;
            }
            // Next to the player it is a real attack (a bite came in 1.4 s): no waiting then.
            const float gap = on_owner ? dist3(natives::coords(g_st.ped), natives::coords(player)) : 99.f;
            if (on_owner && (gap < 4.f || g_script_ms - since >= 1500)) {
                const ULONGLONG waited = g_script_ms - since;
                since = 0;
                since_for = {};
                logf("guard: pet targeted owner — reset (%.1f m away, %llu ms, hit by the player=%d)", gap,
                     (unsigned long long)waited, (int)natives::damaged_by(g_st.ped, player));
                g_auto_backoff = true;
                natives::clear_tasks(g_st.ped, true);
                clear_attack_state();
                befriend_owner(g_st.ped);
                restore_safe_combat_defaults(g_st.ped);
                apply_follow();
            }
        }
        return;
    }
    Entity bad{};
    if (!pet_targeting_owner(&bad)) return;
    // Right after letting go of a toy the pet can turn on the player (real combat tasks, seen at every drop): stop that at
    // once and play on. A pet that does it more than a few times, or at any other moment, gets the full reset below.
    if ((g_play || g_st.mode == Mode::Staying) && g_drop_at && g_script_ms - g_drop_at < 3000 && g_drop_calms <= 4) {
        static ULONGLONG calmed = 0;
        if (g_drop_calms && g_script_ms - calmed < 400) return;  // give the last one a moment to work
        calmed = g_script_ms;
        ++g_drop_calms;
        logf("play: pet turned on the owner after a drop (%d) - calmed", g_drop_calms);
        natives::clear_tasks(g_st.ped, true);
        clear_attack_state();
        befriend_owner(g_st.ped);
        restore_safe_combat_defaults(g_st.ped);
        g_excited = false;
        if (g_st.mode == Mode::Staying) sit_down();  // an order to sit made it let go
        else if (g_fetch == Fetch::Chase) g_fetch_sent = false;  // the player threw again already: send it once more
        else if (g_fetch == Fetch::Return) natives::task_follow(g_st.ped, natives::player_ped());
        else play_settle();
        return;
    }
    logf("guard: pet targeted owner — reset (hit by the player=%d)", (int)natives::damaged_by(g_st.ped, natives::player_ped()));
    natives::clear_tasks(g_st.ped, true);
    clear_attack_state();
    befriend_owner(g_st.ped);
    restore_safe_combat_defaults(g_st.ped);
    apply_follow();
}

void apply_follow() {
    if (!alive() || g_st.carried) return;
    if (g_st.veh_hitch || g_st.veh_escort) {
        // Riding: attached and frozen. Only leave_vehicle() takes it off properly; until then it stays aboard.
        clear_attack_state();
        logf("follow: riding along, stays aboard");
        return;
    }
    auto player = natives::player_ped();
    clear_attack_state();
    befriend_owner(g_st.ped);
    restore_safe_combat_defaults(g_st.ped);
    natives::set_blocking(g_st.ped, true);
    natives::clear_tasks(g_st.ped, false);
    natives::task_follow(g_st.ped, player);
    natives::set_move_rate(g_st.ped, g_set.hunger < 30.f ? 0.85f : 1.05f);
    g_st.mode = Mode::Following;
    g_st.status = tr(g_set.lang_enum(), "status_following");
    g_st.last_follow = GetTickCount64();
    g_st.in_vehicle = false;
    g_st.veh_hitch = false;
    g_st.veh_escort = false;
    g_st.veh = {};
    g_st.veh_seat = -1;
    logf("pet task: FOLLOW pet a=%016llX b=%016llX → player a=%016llX b=%016llX",
         (unsigned long long)g_st.ped.a, (unsigned long long)g_st.ped.b, (unsigned long long)player.a,
         (unsigned long long)player.b);
}

void put_down_at(Vector3 pos, float heading) {
    if (!alive()) return;
    __try {
        if (natives::is_attached(g_st.ped)) natives::detach_entity(g_st.ped, true, true);
        natives::freeze_position(g_st.ped, false);
        natives::set_collision(g_st.ped, true, true);
        natives::set_can_ragdoll(g_st.ped, true);
        float gz = pos.z;
        if (natives::get_ground_z(Vector3::make(pos.x, pos.y, pos.z + 2.f), &gz)) pos.z = gz + 0.05f;
        natives::set_coords(g_st.ped, pos, false);
        natives::set_heading(g_st.ped, heading);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("pet put_down faulted");
    }
    g_st.carried = false;
    if (g_st.mode == Mode::Carried) g_st.mode = Mode::Following;
}

void drop_carry(const char* reason) {
    if (!g_st.carried && g_st.mode != Mode::Carried) return;
    logf("pet carry: drop (%s)", reason);
    auto player = natives::player_ped();
    Vector3 pos = natives::offset_from(player, Vector3::make(0.f, 0.8f, 0.f));
    put_down_at(pos, natives::heading(player));
    g_st.status = tr(g_set.lang_enum(), "status_put_down");
    overlay_toast(g_st.status.c_str());
    apply_follow();
}

void begin_dismiss_op(const char* reason) {
    // Never start a dismiss while spawn/async task is live — cancel the slot first.
    if (spawn_busy() || g_op == PetOp::Spawning) {
        logi("pet dismiss: cancelling live spawn slot first");
        spawn_cancel();
    }
    if (!g_st.ped.valid()) {
        spawn_unpin_live();  // no ped — still drop any leftover pin
        g_op = PetOp::Cooldown;
        g_cooldown_until = GetTickCount64() + kOpCooldownMs;
        g_st.mode = Mode::Dismissed;
        set_wait_status();
        return;
    }

    Ped old = g_st.ped;
    const uint64_t wa = old.a, wb = old.b;
    logi("pet dismiss begin: %s a=%016llX b=%016llX live_pin=0x%08X", reason ? reason : "?",
         (unsigned long long)wa, (unsigned long long)wb, (unsigned)spawn_live_pin_handle());

    // Safer dismiss (this tick): clear_tasks → SET_MISSION → clear refs.
    // DELETE_PED runs on a later tick after unpin — never same-frame as clear_refs.
    __try {
        logi("pet dismiss: before clear_tasks");
        natives::clear_tasks(old, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logi("pet dismiss: clear_tasks faulted");
    }
    __try {
        logi("pet dismiss: before SET_ENTITY_AS_MISSION_ENTITY");
        natives::set_mission(old);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logi("pet dismiss: set_mission faulted");
    }

    clear_pet_runtime_refs(reason);
    g_st.ped = {};  // AI/cmds must not touch this handle again
    g_st.mode = Mode::Dismissed;

    g_dismiss_watch = Entity{wa, wb};
    g_dismiss_started = GetTickCount64();
    g_dismiss_frames = 0;
    g_dismiss_deleted = false;
    g_dismiss_gone_streak = 0;
    g_op = PetOp::Dismissing;
    set_wait_status();
    overlay_toast(g_st.status.c_str());
    logi("pet dismiss: armed — delete deferred %d frame(s)", kDismissDeleteDelayFrames);
}

// Legacy name used by vehicle/carry paths that must drop the ped immediately while locked.
void dismiss_current_ped(const char* reason) { begin_dismiss_op(reason); }

bool ped_in_this_vehicle(Ped p, Vehicle v) {
    if (!p.valid() || !v.valid()) return false;
    bool ok = false;
    __try {
        ok = natives::is_ped_in_vehicle(p, v, false) || natives::in_any_vehicle(p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

int find_free_seat(Vehicle veh) {
    // Scarlett: -1 driver, -2 first free passenger, 0+ indexed passengers.
    for (int seat : {0, 1, 2, 3, 4, 5}) {
        bool free = false;
        __try {
            free = natives::seat_free(veh, seat);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            free = false;
        }
        logf("veh seat_free seat=%d -> %d", seat, (int)free);
        if (free) return seat;
    }
    return -1;
}

void restore_pet_visibility() {
    if (!alive()) return;
    __try {
        natives::set_entity_visible(g_st.ped, true);
        natives::reset_entity_alpha(g_st.ped);
        natives::set_collision(g_st.ped, true, true);
        natives::freeze_position(g_st.ped, false);
        natives::set_leg_ik(g_st.ped, 2);
        natives::set_can_ragdoll(g_st.ped, true);
        if (natives::is_attached(g_st.ped)) natives::detach_entity(g_st.ped, true, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("veh: restore visibility faulted");
    }
}

// --- Sitting. Scenario names found by their hashes in the game's scenario tables (data.rpf). Each is tried and checked;
// small dogs have their own. A pet that takes none of them just stands.
struct SitPose {
    const char* name;
    Species species;
    bool small;  // only for small breeds
};
constexpr SitPose kSitPoses[] = {{"ANIMAL_DOG_SIT_SMALL", Species::Dog, true}, {"ANIMAL_DOG_SIT", Species::Dog, false},
                                 {"ANIMAL_DOG_REST_SMALL", Species::Dog, true}, {"ANIMAL_DOG_REST", Species::Dog, false},
                                 {"ANIMAL_CAT_SIT", Species::Cat, false},      {"ANIMAL_CAT_REST", Species::Cat, false}};
constexpr int kSitPoseCount = sizeof(kSitPoses) / sizeof(kSitPoses[0]);
constexpr ULONGLONG kSitCheckMs = 1500;
ULONGLONG g_sit_at = 0;       // g_script_ms when it was started
bool g_sit_checked = false;

bool sit_next_pose() {
    const Breed& breed = pet_breed(g_st, g_set);
    while (++g_sit_pose < kSitPoseCount) {
        const SitPose& pose = kSitPoses[g_sit_pose];
        if (pose.species != breed.species || (pose.small && breed.size != PetSize::Small)) continue;
        const uint32_t name = natives::joaat(kSitPoses[g_sit_pose].name);
        if (g_st.veh_hitch && natives::does_exist(g_st.veh)) {
            drop_ride_spot();
            g_ride_spot = natives::create_scenario_point_on(g_st.veh, name, g_ride_point, 0.f);
            if (!g_ride_spot.valid() || !natives::scenario_point_exists(g_ride_spot)) {
                logf("ride: no point for %s, fault=%u", pose.name, native_last_fault());
                g_ride_spot = {};
                continue;
            }
            const Vector3 is = natives::offset_from_world(g_st.veh, natives::scenario_point_coords(g_ride_spot));
            logf("ride: point at (%.2f,%.2f,%.2f), wanted (%.2f,%.2f,%.2f)", is.x, is.y, is.z, g_ride_point.x,
                 g_ride_point.y, g_ride_point.z);
            if (dist3(is, g_ride_point) > 0.5f) {
                logf("ride: that is not in the vehicle, no sitting");
                drop_ride_spot();
                continue;
            }
            natives::use_scenario_point(g_st.ped, g_ride_spot);
        } else {
            natives::start_scenario(g_st.ped, name);
        }
        logf("sit: trying %s fault=%u", kSitPoses[g_sit_pose].name, native_last_fault());
        g_sit_at = g_script_ms;
        g_sit_checked = false;
        return true;
    }
    g_sit_pose = -1;
    return false;
}

void sit_down() {
    g_sit_pose = -1;
    if (!sit_next_pose()) natives::task_stand(g_st.ped, 600000);
}

void tick_sit() {
    if (g_sit_pose < 0) return;
    if (!alive() || (g_st.mode != Mode::Staying && !g_st.veh_hitch)) {
        g_sit_pose = -1;
        return;
    }
    if (g_sit_checked || g_script_ms - g_sit_at < kSitCheckMs) return;
    g_sit_checked = true;
    const bool ok = natives::using_scenario(g_st.ped, natives::joaat(kSitPoses[g_sit_pose].name));
    logf("sit: %s %s", kSitPoses[g_sit_pose].name, ok ? "works" : "did not take");
    if (ok && g_st.veh_hitch) {
        g_ride_check = 2;
        g_ride_check_at = g_script_ms + 1500;  // it has to be in the pose by then
        g_ride_told = false;
        g_ride_good = 0;
    }
    if (!ok && !sit_next_pose()) {
        natives::clear_tasks(g_st.ped, false);
        natives::task_stand(g_st.ped, 600000);
    }
}


// --- Riding. A pose holds the pet to a point and pulls it there, attached or not: started "in place" that is the ground
// under the car, and the pet sat half a metre in the floor. A point in the world stays behind when driving off. So the
// pose gets a scenario point that belongs to the vehicle, on the floor of the seat or truck bed, found by the height of
// the paws while the pet stands there. Starting a pose breaks the attachment: see ride_loose().
Vector3 g_ride_at{};        // where it is attached, in the vehicle's space
int g_ride_bone = 0;
float g_ride_floor = 0.f;   // height of the lowest paw while standing
bool g_ride_floor_known = false;
Vector3 g_ride_start{};     // where it stood, in the vehicle's space

// Lowest paw, or false if this model has none of the usual bones.
bool lowest_paw(float& z) {
    static const char* const kPaws[] = {"SKEL_L_Foot", "SKEL_R_Foot", "SKEL_L_Hand", "SKEL_R_Hand", "SKEL_L_Toe0", "SKEL_R_Toe0"};
    bool any = false;
    for (const char* n : kPaws) {
        const int b = natives::entity_bone_index_by_name(g_st.ped, natives::joaat(n));
        if (b < 0) continue;
        const float h = natives::offset_from_world(g_st.veh, natives::world_pos_of_bone(g_st.ped, b)).z;
        z = any ? (std::min)(z, h) : h;
        any = true;
    }
    return any;
}

void drop_ride_spot() {
    if (g_ride_spot.valid()) {
        if (alive()) natives::clear_tasks(g_st.ped, true);  // not while the pet still uses it
        if (natives::scenario_point_exists(g_ride_spot)) natives::delete_scenario_point(g_ride_spot);
    }
    g_ride_spot = {};
    g_ride_loose = 0;
    g_ride_free = false;
}

void attach_riding() {
    natives::attach_to_entity(g_st.ped, g_st.veh, g_ride_bone, g_ride_at, Vector3::make(0.f, 0.f, 0.f), true, false, true);
}

// The attachment is gone. True if the pose goes on: attached again without touching its tasks, and if the pose keeps
// breaking that, held by the pose's own point alone. tick_ride() checks where it is.
bool ride_loose() {
    if (g_sit_pose < 0 || !g_ride_spot.valid() || !natives::does_exist(g_st.veh)) return false;
    if (g_ride_free) return true;
    if (++g_ride_loose <= 3) {
        attach_riding();
        logf("ride: the pose let go of the vehicle, attached again (%d) -> %d", g_ride_loose, (int)natives::is_attached(g_st.ped));
        return true;
    }
    logf("ride: the pose holds it alone");
    g_ride_free = true;
    natives::freeze_position(g_st.ped, false);
    if (g_sit_checked) {
        g_ride_check = 2;
        g_ride_check_at = g_script_ms + 300;
    }
    return true;
}

// Vehicles where the pose lifted the pet out of the seat, like the closed cabin of a helicopter that pushed it up
// onto the rotor. It stands in those from the start.
std::vector<uint64_t> g_no_sit_models;

bool no_sit_here() {
    const uint64_t m = natives::get_entity_model(g_st.veh);
    return std::find(g_no_sit_models.begin(), g_no_sit_models.end(), m) != g_no_sit_models.end();
}

// Sits down, or stands if the pose did not hold too often.
void ride_sit() {
    const bool known_bad = no_sit_here();
    if (!known_bad && g_ride_misses < 3 && g_ride_total < 8) return sit_down();
    logf("ride: the pose does not hold here, standing instead%s", known_bad ? " (this vehicle)" : "");
    natives::task_stand(g_st.ped, 600000);
}

// Steps: 1 measure standing, then sit down. 2 (it sits) keep an eye on the height.
void tick_ride() {
    if (!g_ride_check || g_script_ms < g_ride_check_at) return;
    if (!alive() || !g_st.veh_hitch || !natives::does_exist(g_st.veh)) {
        g_ride_check = 0;
        return;
    }
    float paw = 0.f;
    const bool known = lowest_paw(paw);
    if (g_ride_check == 1) {
        g_ride_floor = known ? paw : g_ride_at.z - 0.43f;  // 0.43: Malinois
        g_ride_floor_known = known;
        g_ride_start = natives::offset_from_world(g_st.veh, natives::coords(g_st.ped));
        g_ride_point = Vector3::make(g_ride_start.x, g_ride_start.y, g_ride_floor);
        g_ride_check = 0;  // goes on when the pose has started, see tick_sit
        logf("ride: attached at z=%.2f, floor at z=%.2f%s", g_ride_at.z, g_ride_floor, known ? "" : " (guessed)");
        ride_sit();
        return;
    }
    g_ride_check_at = g_script_ms + 1000;
    if (!g_ride_floor_known) return;
    const float off = paw - g_ride_floor;
    const Vector3 is = natives::offset_from_world(g_st.veh, natives::coords(g_st.ped));
    const float aside = std::hypot(is.x - g_ride_start.x, is.y - g_ride_start.y);
    const bool sits = g_sit_pose >= 0 && natives::is_task_active(g_st.ped, kTaskPosing);
    if (sits && std::fabs(off) < 0.12f && aside < 0.4f) {
        if (g_ride_misses || !g_ride_told)
            logf("ride: sits, paws %.2f m off the floor, %.2f m aside, attached=%d", off, aside, (int)natives::is_attached(g_st.ped));
        g_ride_told = true;
        g_ride_sat_well = true;
        g_ride_misses = 0;
        if (++g_ride_good >= 10) g_ride_total = 0;  // sits well: a bump now and then on a long drive is no reason to give up
        return;
    }
    g_ride_good = 0;
    ++g_ride_misses;
    ++g_ride_total;
    logf("ride: sits=%d, paws %.2f m off the floor, %.2f m aside (%d, %d in this ride)", (int)sits, off, aside,
         g_ride_misses, g_ride_total);
    if (sits && off > 0.5f && !g_ride_sat_well && !no_sit_here()) {  // pushed up out of the seat at once: a retry climbs higher
        g_no_sit_models.push_back(natives::get_entity_model(g_st.veh));
        logf("ride: the vehicle pushes it up, it stands in this one");
    }
    natives::clear_tasks(g_st.ped, true);
    drop_ride_spot();
    natives::freeze_position(g_st.ped, true);
    attach_riding();
    g_sit_pose = -1;
    g_ride_check = 0;
    if (sits && std::fabs(off) < 0.6f && aside < 0.4f) g_ride_point.z -= off;  // the point may mean another part of it than its paws
    ride_sit();
}

bool hitch_to_vehicle(Vehicle veh) {
    logf("veh hitch: ATTACH_ENTITY_TO_ENTITY fallback ped a=%016llX b=%016llX veh a=%016llX b=%016llX",
         (unsigned long long)g_st.ped.a, (unsigned long long)g_st.ped.b, (unsigned long long)veh.a,
         (unsigned long long)veh.b);
    const Config& cfg = config_get();
    auto& breed = pet_breed(g_st, g_set);
    const bool small = breed.size == PetSize::Small;
    // Fallback cabin offsets (vehicle-local) when bone probe fails — inside passenger seat.
    float ox = small ? 0.22f : 0.30f;
    float oy = 0.05f;
    float oz = small ? 0.42f : 0.55f;
    int bone = 0;
    const char* bone_name = "root";
    uint32_t bone_hash = 0;
    bool used_auto = true;

    __try {
        struct BoneTry {
            const char* name;
            uint32_t hash;
        };
        const int place = g_set.seat;
        BoneTry tries[] = {{place == 1 ? "seat_pside_r" : "seat_pside_f",
                            natives::joaat(place == 1 ? "seat_pside_r" : "seat_pside_f")},
                           {place == 1 ? "seat_dside_r" : "seat_dside_f",
                            natives::joaat(place == 1 ? "seat_dside_r" : "seat_dside_f")},
                           {"seat_pside_f", natives::joaat("seat_pside_f")},  // no back seat: front
                           {"chassis", natives::joaat("chassis")},
                           {"bodyshell", natives::joaat("bodyshell")}};
        int seat_bone = -1;
        const char* seat_name = nullptr;
        uint32_t seat_hash = 0;
        int chassis_bone = 0;
        for (auto& t : tries) {
            int b = natives::entity_bone_index_by_name(veh, t.hash);
            if (b < 0) continue;
            if (!seat_name && (t.name[0] == 's')) {
                seat_bone = b;
                seat_name = t.name;
                seat_hash = t.hash;
            }
            if (t.name[0] == 'c' || t.name[0] == 'b') {
                chassis_bone = b;
                if (!seat_name) {
                    bone_name = t.name;
                    bone_hash = t.hash;
                }
            }
        }

        // Prefer attaching to chassis/root with a vehicle-local cabin offset derived from the seat bone.
        if (seat_bone >= 0) {
            Vector3 world = natives::world_pos_of_bone(veh, seat_bone);
            Vector3 local = natives::offset_from_world(veh, world);
            // Pull toward centreline (x → 0) and lift onto the cushion; scale for pet size.
            float inward = small ? 0.18f : 0.28f;
            float lift = small ? 0.12f : 0.22f;
            float pulled_x = local.x * 0.15f;  // mostly towards 0
            if (local.x > 0.05f) pulled_x = (std::max)(0.08f, local.x - inward);
            else if (local.x < -0.05f) pulled_x = (std::min)(-0.08f, local.x + inward);
            ox = pulled_x;
            oy = local.y + (small ? 0.02f : 0.05f);
            oz = local.z + lift;
            bone = chassis_bone;  // vehicle-local offset → root/chassis
            bone_name = seat_name;
            bone_hash = seat_hash;
            logf("veh hitch: seat bone=%s hash=0x%08X index=%d world=(%.2f,%.2f,%.2f) local=(%.2f,%.2f,%.2f)",
                 seat_name, (unsigned)seat_hash, seat_bone, world.x, world.y, world.z, local.x, local.y, local.z);
        } else {
            bone = chassis_bone;
            logf("veh hitch: seat bone missing — fallback cabin offset");
        }
        if (place == 2) {  // the middle of the bed: between the rear wheels, above them
            const int wheel = natives::entity_bone_index_by_name(veh, natives::joaat("wheel_lr"));
            Vector3 w = Vector3::make(0.f, -1.4f, 0.f);
            if (wheel >= 0) w = natives::offset_from_world(veh, natives::world_pos_of_bone(veh, wheel));
            ox = 0.f;
            oy = w.y;
            oz = w.z + 0.95f;
            bone_name = "bed";
            logf("veh hitch: bed, wheel_lr bone=%d local=(%.2f,%.2f,%.2f)", wheel, w.x, w.y, w.z);
        }

        if (cfg.veh_seat_offset_x != 0.f) {
            ox = cfg.veh_seat_offset_x;
            used_auto = false;
        }
        if (cfg.veh_seat_offset_y != 0.f) {
            oy = cfg.veh_seat_offset_y;
            used_auto = false;
        }
        if (cfg.veh_seat_offset_z != 0.f) {
            oz = cfg.veh_seat_offset_z;
            used_auto = false;
        }

        logf("veh hitch: bone=%s hash=0x%08X attach_index=%d offset=(%.3f,%.3f,%.3f) auto=%d small=%d", bone_name,
             (unsigned)bone_hash, bone, ox, oy, oz, (int)used_auto, (int)small);

        natives::clear_tasks(g_st.ped, true);
        drop_ride_spot();
        natives::set_blocking(g_st.ped, true);
        natives::set_can_ragdoll(g_st.ped, false);
        natives::set_collision(g_st.ped, false, true);
        natives::set_no_collision_entity(g_st.ped, veh, false);
        // Face forward in the cabin (0° relative to vehicle forward).
        natives::attach_to_entity(g_st.ped, veh, bone, Vector3::make(ox, oy, oz), Vector3::make(0.f, 0.f, 0.f), true,
                                  false, true);
        natives::freeze_position(g_st.ped, true);
        natives::set_leg_ik(g_st.ped, 0);
        g_ride_at = Vector3::make(ox, oy, oz);
        g_ride_bone = bone;
        g_ride_check = 1;
        g_ride_check_at = g_script_ms + 500;
        g_sit_pose = -1;
        Vector3 final_pos = natives::coords(g_st.ped);
        logf("veh hitch: final pos=(%.2f,%.2f,%.2f)", final_pos.x, final_pos.y, final_pos.z);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("veh hitch: attach faulted");
        restore_pet_visibility();  // not left frozen and without collision
        return false;
    }
    bool attached = false;
    __try {
        attached = natives::is_attached(g_st.ped);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        attached = false;
    }
    logf("veh hitch: attached=%d bone=%d offset=(%.3f,%.3f,%.3f)", (int)attached, bone, ox, oy, oz);
    if (!attached) {
        restore_pet_visibility();
        return false;
    }
    g_st.veh_hitch = true;
    g_st.veh_escort = false;
    g_st.in_vehicle = false;  // not a real seat — keep state honest
    g_st.mode = Mode::Vehicle;
    g_st.veh = veh;
    g_st.status = tr(g_set.lang_enum(), "status_vehicle");
    overlay_toast(g_st.status.c_str());
    return true;  // tick_ride() makes it sit
}

bool escort_hide_pet(Vehicle veh) {
    logf("veh escort: hide pet until player exits (seat/warp/hitch failed)");
    __try {
        natives::clear_tasks(g_st.ped, true);
        natives::set_entity_visible(g_st.ped, false);
        natives::set_collision(g_st.ped, false, true);
        natives::freeze_position(g_st.ped, true);
        natives::set_blocking(g_st.ped, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("veh escort: hide faulted");
        return false;
    }
    g_st.veh_escort = true;
    g_st.veh_hitch = false;
    g_st.in_vehicle = false;
    g_st.mode = Mode::Vehicle;
    g_st.veh = veh;
    g_st.status = tr(g_set.lang_enum(), "status_vehicle");
    return true;
}

// Returns true only when IS_PED_IN_VEHICLE / in_any confirms seating.

void try_enter_vehicle(Vehicle veh) {
    if (!alive() || !veh.valid()) {
        logf("veh enter abort: alive=%d veh.valid=%d", (int)alive(), (int)veh.valid());
        return;
    }
    if (g_st.carried) drop_carry("enter vehicle");
    if (g_st.veh_hitch || g_st.veh_escort) return;  // already on a fallback path

    ULONGLONG now = GetTickCount64();
    if (g_st.veh_attempts >= kVehMaxAttempts) {
        if (now - g_st.last_veh_try > 10000)
            logf("veh: giving up seating (attempts=%d) — hitch/escort active or pending", g_st.veh_attempts);
        return;
    }
    if (now - g_st.last_veh_try < kVehAttemptCooldownMs && g_st.veh_attempts > 0) return;

    g_st.last_veh_try = now;
    g_st.veh_attempts++;
    g_st.veh = veh;

    float d = dist3(natives::coords(g_st.ped), natives::coords(veh));
    logf("veh enter attempt=%d/%d dist=%.1f ", g_st.veh_attempts,
         kVehMaxAttempts, d);

    // The game never lets an animal into a real seat (0 of 630 tries), so it is attached to one right away.
    if (hitch_to_vehicle(veh)) return;
    if (g_st.veh_attempts >= kVehMaxAttempts) {
        escort_hide_pet(veh);
        return;
    }

    // Keep mode EnteringVehicle so tick can retry with backoff (not every frame).
    g_st.mode = Mode::EnteringVehicle;
    g_st.in_vehicle = false;
    g_st.status = tr(g_set.lang_enum(), "status_entering_vehicle");
}

void leave_vehicle() {
    g_ride_misses = g_ride_total = 0;
    g_ride_sat_well = false;
    g_sit_pose = -1;
    drop_ride_spot();
    if (!alive() && !g_st.veh_escort && !g_st.veh_hitch) return;
    Vehicle veh = g_st.veh.valid() ? g_st.veh : natives::vehicle_using(g_st.ped);
    logf("veh leave: hitch=%d escort=%d in_vehicle=%d vin=%d", (int)g_st.veh_hitch, (int)g_st.veh_escort,
         (int)g_st.in_vehicle, (int)(alive() && natives::in_any_vehicle(g_st.ped)));

    auto player = natives::player_ped();
    if (g_st.veh_hitch || g_st.veh_escort) {
        natives::clear_tasks(g_st.ped, true);  // at once: its pose holds it to a point in the vehicle
        restore_pet_visibility();
        Vector3 pos = natives::offset_from(player, Vector3::make(0.f, -1.8f, 0.f));
        float gz = pos.z;
        if (natives::get_ground_z(Vector3::make(pos.x, pos.y, pos.z + 3.f), &gz)) pos.z = gz + 0.1f;
        __try {
            natives::set_coords(g_st.ped, pos, false);
            natives::set_heading(g_st.ped, natives::heading(player));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            logf("veh leave: place beside player faulted");
        }
    } else {
        __try {
            if (veh.valid()) natives::task_leave_veh(g_st.ped, veh, 0);
            natives::task_leave_any(g_st.ped);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            logf("veh leave task faulted");
        }
        if (alive() && natives::in_any_vehicle(g_st.ped)) {
            logf("veh leave: still inside — warp out beside player");
            Vector3 pos = natives::offset_from(player, Vector3::make(0.f, -1.5f, 0.f));
            float gz = pos.z;
            if (natives::get_ground_z(Vector3::make(pos.x, pos.y, pos.z + 3.f), &gz)) pos.z = gz + 0.1f;
            __try {
                natives::clear_tasks(g_st.ped, true);
                natives::set_coords(g_st.ped, pos, false);
                natives::set_heading(g_st.ped, natives::heading(player));
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                logf("veh leave warp faulted");
            }
        }
    }

    g_st.in_vehicle = false;
    g_st.veh_hitch = false;
    g_st.veh_escort = false;
    g_st.veh_attempts = 0;
    g_st.veh = {};
    g_st.veh_seat = -1;
    apply_follow();
}

void tick_vehicle() {
    if (!g_set.vehicle_passenger || !alive()) return;
    if (g_st.mode == Mode::Staying || g_st.mode == Mode::Attacking || g_st.mode == Mode::Roaming) return;
    if (g_st.mode == Mode::Carried) return;

    auto player = natives::player_ped();
    if (!player.valid()) return;

    // Alligators do not enter / hitch vehicles — teleport-follow handles driving.
    if (g_set.species_enum() == Species::Alligator) {
        if (g_st.veh_hitch || g_st.veh_escort || g_st.in_vehicle || g_st.mode == Mode::Vehicle ||
            g_st.mode == Mode::EnteringVehicle) {
            leave_vehicle();
        }
        return;
    }

    bool pin = false, vin = false;
    Vehicle pveh{};
    __try {
        pin = natives::in_any_vehicle(player);
        vin = natives::in_any_vehicle(g_st.ped);
        if (pin) pveh = natives::vehicle_using(player);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("veh probe faulted");
        return;
    }

    ULONGLONG now = GetTickCount64();

    // Hitch / escort: pet rides with the car without a real seat.
    if (pin && (g_st.veh_hitch || g_st.veh_escort)) {
        if (pveh.valid() && g_st.veh.valid() && !same_entity(pveh, g_st.veh)) {
            logf("veh: player changed vehicles - pet comes along");
            leave_vehicle();
            return;
        }
        g_aboard_at = g_script_ms;
        g_st.mode = Mode::Vehicle;
        if (g_st.veh_hitch && pveh.valid() && !natives::is_attached(g_st.ped) && !ride_loose()) {
            ++g_ride_misses;
            ++g_ride_total;
            logf("veh hitch: lost attach — re-hitch (%d, %d in this ride)", g_ride_misses, g_ride_total);
            if (!hitch_to_vehicle(pveh)) escort_hide_pet(pveh);
        }
        return;
    }

    if (g_st.mode == Mode::EnteringVehicle) {
        if (vin) {
            logf("veh enter success (vin=1) seat=%d", g_st.veh_seat);
            g_st.in_vehicle = true;
            g_st.veh_attempts = 0;
            g_st.mode = Mode::Vehicle;
            g_st.status = tr(g_set.lang_enum(), "status_vehicle");
            return;
        }
        if (!pin) {
            logf("veh enter cancelled — player left vehicle");
            g_st.veh_attempts = 0;
            apply_follow();
            return;
        }
        // Retry with cooldown; never spam every tick.
        if (now - g_st.last_veh_try >= kVehAttemptCooldownMs) try_enter_vehicle(pveh.valid() ? pveh : g_st.veh);
        return;
    }

    if (pin && !vin && !g_st.veh_hitch && !g_st.veh_escort) {
        if (!pveh.valid()) {
            logf("veh: player in vehicle but GET_VEHICLE_PED_IS_USING invalid");
            return;
        }
        // Always respect cooldown — even if a previous failed warp wrongly left mode=Vehicle.
        if (now - g_st.last_veh_try < kVehAttemptCooldownMs && g_st.veh_attempts > 0) return;
        if (g_st.veh_attempts >= kVehMaxAttempts) {
            if (!g_st.veh_hitch && !g_st.veh_escort) {
                logf("veh: max attempts reached — hitch/escort");
                if (!hitch_to_vehicle(pveh)) escort_hide_pet(pveh);
            }
            return;
        }
        logf("veh: player IN vehicle a=%016llX b=%016llX — seating pet (attempt next)",
             (unsigned long long)pveh.a, (unsigned long long)pveh.b);
        try_enter_vehicle(pveh);
        return;
    }

    // On a boat the player walks around the deck: the pet stays aboard for as long as the player does.
    if (!pin && g_st.veh_hitch && g_st.veh.valid() && natives::does_exist(g_st.veh) && natives::is_boat(g_st.veh)) {
        // The game only says that it is some vehicle, so the player also has to be near this one.
        const bool on = natives::is_on_vehicle(player) && dist3(natives::coords(player), natives::coords(g_st.veh)) < 30.f;
        static int told = -1;
        if (told != (int)on) logf("veh: boat, player %s", on ? "still on deck - pet stays aboard" : "not on deck");
        told = on;
        if (on) g_aboard_at = g_script_ms;
        if (on && !natives::is_attached(g_st.ped)) ride_loose();
        if (on || g_script_ms - g_aboard_at < 2500) return;  // standing up, or a hop on deck, is not leaving
    }

    if (!pin && (vin || g_st.in_vehicle || g_st.veh_hitch || g_st.veh_escort || g_st.mode == Mode::Vehicle ||
                 g_st.mode == Mode::EnteringVehicle)) {
        logf("veh: player OUT — pet leaving (vin=%d in_vehicle=%d hitch=%d escort=%d)", (int)vin,
             (int)g_st.in_vehicle, (int)g_st.veh_hitch, (int)g_st.veh_escort);
        leave_vehicle();
        return;
    }

    if (pin && vin) {
        g_st.mode = Mode::Vehicle;
        g_st.in_vehicle = true;
        g_st.veh_attempts = 0;
        natives::set_blocking(g_st.ped, true);
    }
}

void tick_teleport() {
    if (g_sniffing) return;  // may be further away than usual; ends by itself when the player leaves
    if (!alive() || g_st.carried || g_st.in_vehicle || g_st.veh_hitch || g_st.veh_escort) return;
    if (g_st.mode == Mode::EnteringVehicle || g_st.mode == Mode::Vehicle || g_st.mode == Mode::Carried) return;
    if (g_st.mode == Mode::Spawning || g_st.mode == Mode::Dismissed || g_st.mode == Mode::Attacking) return;
    if (g_st.mode == Mode::Roaming) {
        g_st.far_since = 0;
        return;
    }

    auto player = natives::player_ped();
    if (!player.valid()) return;
    // Dogs/cats skip teleport while the player drives (vehicle hitch handles that).
    // Alligators never enter cars — keep teleporting beside the moving vehicle.
    if (natives::in_any_vehicle(player) && g_set.species_enum() != Species::Alligator) return;

    Vector3 a = natives::coords(player);
    Vector3 b = natives::coords(g_st.ped);
    float d = dist3(a, b);
    ULONGLONG now = GetTickCount64();

    if (d > g_teleport_distance) {
        if (!g_st.far_since) g_st.far_since = now;
        // Immediate warp when very far; short delay when just over threshold (stuck).
        bool due = d > g_teleport_distance * 1.5f || (now - g_st.far_since > kFarStuckMs);
        if (!due) return;
        if (now - g_st.last_teleport < 2000) return;

        Vector3 dest = natives::offset_from(player, Vector3::make(0.f, -2.5f, 0.f));
        Vector3 safe = dest;
        bool got_safe = false;
        __try {
            got_safe = natives::get_safe_coord(dest, true, &safe, 16);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            got_safe = false;
        }
        if (!got_safe) safe = dest;
        float gz = safe.z;
        if (natives::get_ground_z(Vector3::make(safe.x, safe.y, safe.z + 5.f), &gz)) safe.z = gz + 0.1f;

        logf("pet teleport: dist=%.1f threshold=%.1f -> (%.2f,%.2f,%.2f) safe=%d", d, g_teleport_distance, safe.x,
             safe.y, safe.z, (int)got_safe);
        __try {
            natives::clear_tasks(g_st.ped, true);
            natives::set_coords(g_st.ped, safe, false);
            natives::set_heading(g_st.ped, natives::heading(player));
            natives::request_collision_at_coord(safe);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            logf("pet teleport faulted");
            return;
        }
        g_st.last_teleport = now;
        g_st.far_since = 0;
        g_st.status = tr(g_set.lang_enum(), "status_teleported");
        overlay_toast(g_st.status.c_str());
        apply_follow();
    } else {
        g_st.far_since = 0;
    }
}

void try_hold_anim() {
    // Scarlett has no corroborated TASK_PLAY_ANIM in the native table we ship.
    // Request a dict and log; skip playback gracefully.
    if (g_hold_dict_tried) return;
    g_hold_dict_tried = true;
    const char* dict = "amb@code_human_wander_idles_fat@male@idle_a";
    g_hold_dict = static_cast<int32_t>(natives::joaat(dict));
    __try {
        natives::request_anim_dict(g_hold_dict);
        bool loaded = natives::has_anim_dict_loaded(g_hold_dict);
        logf("pet carry: REQUEST_ANIM_DICT hash=0x%08X loaded=%d — playback skipped (no TASK_PLAY_ANIM)",
             (unsigned)g_hold_dict, (int)loaded);
        if (loaded) natives::remove_anim_dict(g_hold_dict);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("pet carry: anim dict request faulted — skipping");
    }
}

void start_carry() {
    if (!alive()) return;
    auto& breed = pet_breed(g_st, g_set);
    if (g_st.in_vehicle || g_st.mode == Mode::EnteringVehicle || g_st.veh_hitch || g_st.veh_escort) {
        logf("pet carry: blocked — in vehicle");
        return;
    }
    clear_attack_state();  // leaving Attacking: release any hold

    auto player = natives::player_ped();
    int bone = natives::ped_bone_index(player, kBoneSpine3);
    if (bone <= 0) bone = natives::ped_bone_index(player, kBoneRHand);

    // Scale attach offset by pet size so large dogs / alligators sit farther out and clip less.
    float sx = 0.15f, sy = 0.25f, sz = 0.15f;
    if (breed.species == Species::Alligator) {
        sx = 0.42f;
        sy = 0.55f;
        sz = 0.28f;
    } else if (breed.size != PetSize::Small) {
        sx = 0.28f;
        sy = 0.40f;
        sz = 0.22f;
    }
    logf("pet carry: attach bone_index=%d breed=%s size=%s offset=(%.2f,%.2f,%.2f)", bone, breed.id,
         breed.size == PetSize::Small ? "small" : "large", sx, sy, sz);

    __try {
        natives::clear_tasks(g_st.ped, true);
        natives::set_blocking(g_st.ped, true);
        natives::set_can_ragdoll(g_st.ped, false);
        natives::set_collision(g_st.ped, false, true);
        natives::set_no_collision_entity(g_st.ped, player, false);
        natives::attach_to_entity(g_st.ped, player, bone, Vector3::make(sx, sy, sz),
                                  Vector3::make(0.f, 90.f, 0.f), true, false, true);
        natives::freeze_position(g_st.ped, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("pet carry: ATTACH faulted");
        g_st.status = tr(g_set.lang_enum(), "status_spawn_fail");
        return;
    }

    try_hold_anim();
    g_st.carried = true;
    g_st.mode = Mode::Carried;
    g_st.status = tr(g_set.lang_enum(), "status_carried");
    overlay_toast(g_st.status.c_str());
    logf("pet carry: ON attached=%d", (int)natives::is_attached(g_st.ped));
}

void finish_spawn_ok(Ped ped) {
    g_look_for = {};
    g_home_declined = false;
    g_home_roam = false;
    // Summon only starts from Idle, so we should not still hold another ped. If we do, orphan it
    // (do not recurse into dismiss/spawn) — handle reuse must never overlap ops.
    if (g_st.ped.valid() && !same_entity(g_st.ped, ped)) {
        logf("spawn: unexpected leftover a=%016llX b=%016llX while adopting a=%016llX b=%016llX — orphan",
             (unsigned long long)g_st.ped.a, (unsigned long long)g_st.ped.b, (unsigned long long)ped.a,
             (unsigned long long)ped.b);
        orphan_push(g_st.ped);
        clear_pet_runtime_refs("spawn leftover");
        g_st.ped = {};
    }
    if (!ped.valid()) {
        logf("spawn: finish_spawn_ok refused — invalid ped handle");
        g_op = PetOp::Cooldown;
        g_cooldown_until = GetTickCount64() + kOpCooldownMs;
        g_st.mode = Mode::Dismissed;
        set_wait_status();
        return;
    }
    bool exists = false;
    __try {
        exists = natives::does_exist(ped);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        exists = false;
    }
    if (!exists) {
        logf("spawn: finish_spawn_ok refused — DOES_ENTITY_EXIST=0 a=%016llX b=%016llX",
             (unsigned long long)ped.a, (unsigned long long)ped.b);
        g_op = PetOp::Cooldown;
        g_cooldown_until = GetTickCount64() + kOpCooldownMs;
        g_st.mode = Mode::Dismissed;
        g_st.status = tr(g_set.lang_enum(), "status_spawn_fail");
        return;
    }

    g_st.ped = ped;
    g_st.carried = false;
    g_st.in_vehicle = false;
    __try {
        natives::set_mission(ped);
        natives::set_blocking(ped, true);
        befriend_owner(ped);
        restore_safe_combat_defaults(ped);
        if (g_set.invincible) natives::set_invincible(ped, true);
        if (g_set.blip) g_st.blip = natives::blip_add(ped);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("spawn: finish_spawn_ok setup faulted");
    }
    g_st.mode = Mode::Following;
    g_op = PetOp::Ready;
    g_ready_at = GetTickCount64();
    char buf[128];
    if (g_want_human)
        snprintf(buf, sizeof(buf), "%s",
                 g_set.lang_enum() == Lang::Tr ? "Test insan pedi spawn edildi" : "Test human ped spawned");
    else
        snprintf(buf, sizeof(buf), g_set.lang_enum() == Lang::Tr ? "%s çağrıldı" : "%s summoned",
                 pet_name(g_st, g_set));
    g_st.status = buf;
    overlay_toast(buf);
    g_want_human = false;
    g_fallback_idx = -1;
    apply_follow();
    logi("pet op -> Ready (dismiss locked %llu ms) a=%016llX b=%016llX",
         (unsigned long long)kOpCooldownMs, (unsigned long long)ped.a, (unsigned long long)ped.b);
}

bool queue_model(uint64_t key, const char* label, SpawnKind kind) {
    logf("pet spawn queue model=0x%016llX label=%s kind=%d", (unsigned long long)key, label, (int)kind);
    return spawn_request(key, g_spawn_pos, g_spawn_heading, kind, label);
}

bool try_next_fallback() {
    g_fallback_idx++;
    if (g_fallback_idx < 0) g_fallback_idx = 0;
    if (g_want_human) {
        if (g_fallback_idx == 0) {
            logf("pet spawn trying human fallback ambient_femalebody");
            g_st.status = tr(g_set.lang_enum(), "status_spawning");
            return queue_model(natives::MODEL_AMBIENT_FEMALEBODY, "ambient_femalebody", SpawnKind::HumanTest);
        }
        return false;
    }
    while (g_fallback_idx < (int)(sizeof(kDogFallbacks) / sizeof(kDogFallbacks[0]))) {
        uint64_t key = kDogFallbacks[g_fallback_idx];
        const char* lab = kDogFallbackLabels[g_fallback_idx];
        auto breed = pet_breed(g_st, g_set);
        if (key == breed.hash64) {
            g_fallback_idx++;
            continue;
        }
        logf("pet spawn trying fallback[%d]=%s", g_fallback_idx, lab);
        g_st.status = tr(g_set.lang_enum(), "status_spawning");
        return queue_model(key, lab, SpawnKind::Pet);
    }
    return false;
}

}  // namespace

PetState& pet_state() { return g_st; }
Settings& pet_settings() { return g_set; }
bool& pet_dirty() { return g_dirty; }

void pet_set_data_dir(const std::wstring& dll_dir) { g_data_dir = dll_dir; }

void pet_save_now() {
    if (g_data_dir.empty()) {
        g_dirty = true;
        logf("settings save deferred — data dir not set");
        return;
    }
    settings_save(g_data_dir, g_set);
    g_dirty = false;
    logf("settings saved immediately lang=%s breed=%s", g_set.lang.c_str(), g_set.breed_id.c_str());
}

void pet_apply_config(const Config& cfg) {
    g_teleport_distance = cfg.teleport_distance;
    g_roam_radius = cfg.roam_radius;
    g_roam_wait_s = cfg.roam_wait_s;
    config_set_runtime(cfg);
    // AND with settings.hud — pet_init may still override stale hud=false when ShowHud=1.
    overlay_set_hud_enabled(cfg.show_hud && g_set.hud);
    logf("pet config: TeleportDistance=%.1f ShowHud=%d settings.hud=%d AttackLethal=%d AttackDps=%.1f VehSeatOffset=(%.2f,%.2f,%.2f)",
         g_teleport_distance, (int)cfg.show_hud, (int)g_set.hud, (int)cfg.attack_lethal, cfg.attack_dps,
         cfg.veh_seat_offset_x, cfg.veh_seat_offset_y, cfg.veh_seat_offset_z);
}

void pet_init(PetState& st, Settings& s) {
    g_set = s;
    g_st = st;
    auto& list = breeds_for(g_set.species_enum());
    for (size_t i = 0; i < list.size(); i++)
        if (list[i].id == g_set.breed_id) g_st.breed_idx = i;
    size_t n = 0;
    auto names = name_presets(g_set.lang_enum(), &n);
    for (size_t i = 0; i < n; i++)
        if (names[i] == g_set.name) g_st.name_idx = i;
    logf("pet_init applied lang=%s species=%s breed=%s name=%s", g_set.lang.c_str(), g_set.species.c_str(),
         g_set.breed_id.c_str(), g_set.name.c_str());
    // ShowHud=1 must win over a stale pets.json hud=false (caused hud_disabled right after world online).
    if (config_get().show_hud && !g_set.hud) {
        logi("hud: enabling — ShowHud=1 overrides pets.json hud=false");
        g_set.hud = true;
        g_dirty = true;
    }
    overlay_set_hud_enabled(config_get().show_hud && g_set.hud);
}

const Breed& pet_breed(const PetState& st, const Settings& s) {
    auto& list = breeds_for(s.species_enum());
    return list[st.breed_idx % list.size()];
}

const char* pet_name(const PetState& st, const Settings& s) {
    size_t n = 0;
    auto names = name_presets(s.lang_enum(), &n);
    if (!n) return s.name.c_str();
    return names[st.name_idx % n];
}

bool pet_alive(const PetState& st) {
    (void)st;
    return alive();
}

void pet_cycle_breed(PetState& st, Settings& s, int dir) {
    if (ops_locked()) {
        logf("breed change ignored — pet op locked (op=%d)", (int)g_op);
        set_wait_status();
        return;
    }
    Species sp = s.species_enum();
    if (!breed_next_available(sp, &st.breed_idx, dir == 0 ? 1 : dir)) return;
    auto& list = breeds_for(sp);
    s.breed_id = list[st.breed_idx].id;
}

void pet_cycle_name(PetState& st, Settings& s, int dir) {
    size_t n = 0;
    auto names = name_presets(s.lang_enum(), &n);
    int ni = (int)n;
    int i = (int)st.name_idx + dir;
    if (i < 0) i = ni - 1;
    if (i >= ni) i = 0;
    st.name_idx = (size_t)i;
    s.name = names[st.name_idx];
}

void pet_toggle_species(PetState& st, Settings& s) {
    if (ops_locked()) {
        logf("species change ignored — pet op locked (op=%d)", (int)g_op);
        set_wait_status();
        return;
    }
    Species next = Species::Dog;
    switch (s.species_enum()) {
        case Species::Dog:
            next = Species::Cat;
            break;
        case Species::Cat:
            next = Species::Alligator;
            break;
        case Species::Alligator:
        default:
            next = Species::Dog;
            break;
    }
    s.set_species(next);
    st.breed_idx = 0;
    breed_next_available(s.species_enum(), &st.breed_idx, 0);
    auto& list = breeds_for(s.species_enum());
    s.breed_id = list[st.breed_idx].id;
}

void pet_summon_or_dismiss() {
    if (ops_locked() || spawn_busy() || g_op == PetOp::Spawning) {
        logi("key Num0 ignored — pet op locked (op=%d spawn_busy=%d)", (int)g_op, (int)spawn_busy());
        set_wait_status();
        overlay_toast(g_st.status.c_str());
        return;
    }
    if (g_op == PetOp::Ready && alive()) {
        if (!can_dismiss_now()) {
            ULONGLONG left = (g_ready_at + kOpCooldownMs) - GetTickCount64();
            logi("key Num0 dismiss ignored — post-spawn cooldown %llu ms left", (unsigned long long)left);
            set_wait_status();
            overlay_toast(g_st.status.c_str());
            return;
        }
        begin_dismiss_op("Num0 dismiss");
        return;
    }
    if (!can_summon_now()) {
        logi("key Num0 summon ignored — not Idle (op=%d)", (int)g_op);
        set_wait_status();
        overlay_toast(g_st.status.c_str());
        return;
    }
    // Idle only — never summon while a previous ped/watch/async task remains.
    if (g_st.ped.valid() || g_dismiss_watch.valid()) {
        logi("summon: refused — leftover ped/watch still held; forcing dismiss wait");
        if (g_st.ped.valid()) begin_dismiss_op("summon clear leftover");
        else {
            g_op = PetOp::Dismissing;
            g_dismiss_started = GetTickCount64();
            set_wait_status();
        }
        return;
    }
    spawn_cancel();  // ensure async slot is empty
    auto player = natives::player_ped();
    if (!player.valid()) {
        logi("summon: player ped invalid");
        g_st.status = tr(g_set.lang_enum(), "status_spawn_fail");
        return;
    }
    orphan_cleanup();
    if (!breed_model_available(pet_breed(g_st, g_set))) {
        pet_cycle_breed(g_st, g_set, 1);
        g_dirty = true;
    }
    g_spawn_pos = natives::offset_from(player, Vector3::make(0, 2, 0));
    g_spawn_heading = natives::heading(player);
    g_want_human = false;
    g_fallback_idx = -1;
    auto breed = pet_breed(g_st, g_set);
    logi("Num0 summon: breed=%s model=0x%016llX", breed.id, (unsigned long long)breed.hash64);
    if (!queue_model(breed.hash64, breed.id, SpawnKind::Pet)) {
        g_st.status = tr(g_set.lang_enum(), "status_spawn_fail");
        overlay_toast(g_st.status.c_str());
        return;
    }
    g_op = PetOp::Spawning;
    g_st.mode = Mode::Spawning;
    g_st.status = tr(g_set.lang_enum(), "status_spawning");
    overlay_toast(g_st.status.c_str());
}

void pet_test_spawn_human() {
    if (ops_locked() || !can_summon_now()) {
        logf("test human spawn ignored — pet op locked (op=%d)", (int)g_op);
        set_wait_status();
        overlay_toast(g_st.status.c_str());
        return;
    }
    if (g_st.ped.valid()) {
        begin_dismiss_op("test human replace");
        return;
    }
    spawn_cancel();
    orphan_cleanup();
    auto player = natives::player_ped();
    if (!player.valid()) return;
    g_spawn_pos = natives::offset_from(player, Vector3::make(0, 2.5f, 0));
    g_spawn_heading = natives::heading(player);
    g_want_human = true;
    g_fallback_idx = -1;
    if (!queue_model(natives::MODEL_AMBIENT_MALEBODY, "ambient_malebody", SpawnKind::HumanTest)) {
        overlay_toast(tr(g_set.lang_enum(), "status_spawn_fail"));
        return;
    }
    g_op = PetOp::Spawning;
    g_st.mode = Mode::Spawning;
    g_st.status = tr(g_set.lang_enum(), "status_spawning");
    overlay_toast(g_set.lang_enum() == Lang::Tr ? "Test: ambient insan pedi çağrılıyor"
                                                : "Test: spawning ambient human ped");
}

bool cmds_allowed() {
    if (ops_locked() || g_op != PetOp::Ready) {
        set_wait_status();
        return false;
    }
    return alive();
}

bool g_auto_paused = false;        // the player called the pet off: stay out until this fight is over
void auto_spare(Entity e);
// Lets go of the target and comes along, but stays in the fight: anyone else who goes for the player is still its business.
// The other orders (come, stay, ...) keep it out until the fight is over.
// Getting up. An order to follow or come lets the pet leave its pose by itself, turned to the player; the walking starts
// as soon as it is out of it. The game's "quick exit" is a flag for one frame that counts when the pose is ended: so the
// pose is ended with it, and it is set again on every tick until the pet is up. A second press, an attack or taking too
// long puts it on its feet at once.
enum class Rise { None, Follow, Come };
Rise g_rise = Rise::None;
ULONGLONG g_rise_at = 0;
constexpr ULONGLONG kRiseMaxMs = 2000;

void go_come() {
    natives::clear_tasks(g_st.ped, false);
    natives::task_go_to(g_st.ped, natives::player_ped());
    g_st.mode = Mode::Coming;
    g_st.status = tr(g_set.lang_enum(), "status_coming");
}

bool can_rise() {
    return alive() && g_st.mode == Mode::Staying && !g_st.veh_hitch && natives::is_task_active(g_st.ped, kTaskPosing);
}

void begin_rise(Rise then) {
    const bool ok = natives::leave_scenario_to(g_st.ped, natives::coords(natives::player_ped()));
    natives::clear_tasks(g_st.ped, false);
    logf("rise: asked to get up -> %d", (int)ok);
    g_rise = then;
    g_rise_at = g_script_ms;
    g_sit_pose = -1;
    g_st.mode = then == Rise::Come ? Mode::Coming : Mode::Following;
    g_st.status = tr(g_set.lang_enum(), then == Rise::Come ? "status_coming" : "status_following");
    g_st.last_follow = GetTickCount64();
}

void tick_rise() {
    if (g_rise == Rise::None) return;
    const Rise then = g_rise;
    if (!alive() || g_st.mode != (then == Rise::Come ? Mode::Coming : Mode::Following)) {
        g_rise = Rise::None;
        return;
    }
    const ULONGLONG t = g_script_ms - g_rise_at;
    const bool down = natives::is_task_active(g_st.ped, kTaskInPose);
    if (down && t < kRiseMaxMs) {
        natives::leave_scenario_to(g_st.ped, natives::coords(natives::player_ped()));
        return;
    }
    logf("rise: %s after %.2f s", down ? "put on its feet" : "up by itself", t / 1000.f);
    if (down) natives::clear_tasks(g_st.ped, true);
    g_rise = Rise::None;
    if (then == Rise::Come) go_come();
    else apply_follow();
}

void pet_cmd_follow() {
    const Entity spared = g_st.mode == Mode::Attacking ? g_st.attack_target : Entity{};
    player_called_off();
    g_auto_paused = false;
    if (spared.valid()) auto_spare(spared);
    const bool rise = can_rise();
    if (!rise) stand_now();
    if (!cmds_allowed()) {
        logf("follow: refused — op=%d alive=%d", (int)g_op, (int)alive());
        return;
    }
    if (g_st.carried) drop_carry("follow cmd");
    if (g_set.hunger < 25.f || g_set.affection < 25.f)
        g_st.status = tr(g_set.lang_enum(), "status_obey_slow");
    logf("follow: command");
    if (!g_st.veh_hitch && !g_st.in_vehicle) whistle(config_get().whistle_volume);
    if (rise) begin_rise(Rise::Follow);
    else apply_follow();
}
// Riding: front seat -> back seat (if the vehicle has one) -> truck bed -> front. The choice is remembered.
void ride_next_place() {
    g_ride_misses = g_ride_total = 0;
    g_ride_sat_well = false;
    Vehicle veh = g_st.veh;
    const int before = g_set.seat;
    int place = (before + 1) % 3;
    if (place == 1 && natives::entity_bone_index_by_name(veh, natives::joaat("seat_pside_r")) < 0 &&
        natives::entity_bone_index_by_name(veh, natives::joaat("seat_dside_r")) < 0) {
        logf("veh: no back seat here");
        place = 2;
    }
    static const char* const kNames[2][3] = {{"Front seat", "Back seat", "Truck bed"}, {"Ön koltuk", "Arka koltuk", "Kasa"}};
    logf("veh: place -> %s", kNames[0][place]);
    g_set.seat = place;
    if (natives::is_attached(g_st.ped)) natives::detach_entity(g_st.ped, false, false);
    if (!hitch_to_vehicle(veh)) {
        logf("veh: could not attach there");
        g_set.seat = before;
        if (!hitch_to_vehicle(veh)) leave_vehicle();
        return;
    }
    pet_dirty() = true;
    overlay_toast(kNames[g_set.lang_enum() == Lang::Tr ? 1 : 0][place]);
}

void pet_cmd_sit() {
    if (g_st.veh_hitch && g_st.veh.valid() && cmds_allowed()) {
        ride_next_place();
        return;
    }
    const bool sits = g_st.mode == Mode::Staying && alive() && natives::is_task_active(g_st.ped, kTaskInPose) &&
                      g_bed == Bed::None && !g_sniffing;  // in those poses it would follow again afterwards
    player_called_off();
    if (sits) return;  // already
    if (!cmds_allowed() || g_st.carried || g_st.in_vehicle || g_st.veh_hitch || g_st.veh_escort) {
        logf("sit: refused op=%d alive=%d carried=%d veh=%d", (int)g_op, (int)alive(), (int)g_st.carried,
             (int)g_st.in_vehicle);
        return;
    }
    clear_attack_state();
    natives::clear_tasks(g_st.ped, false);
    sit_down();
    g_st.mode = Mode::Staying;
    g_st.status = tr(g_set.lang_enum(), "status_staying");
}
void pet_cmd_come() {
    player_called_off();
    const bool rise = can_rise();
    if (!rise) stand_now();
    if (!cmds_allowed() || g_st.carried || g_st.in_vehicle || g_st.veh_hitch || g_st.veh_escort) {
        logf("come: refused op=%d", (int)g_op);
        return;
    }
    clear_attack_state();
    if (rise) begin_rise(Rise::Come);
    else go_come();
    logf("come: TASK_GO_TO_ENTITY player");
}
// The roam's radius: a home roam inside the house roams in less after the pet found its way out.
float roam_radius_now(bool home) {
    return home && g_home_inside != 0 ? (std::min)(g_roam_radius, (std::max)(2.5f, g_roam_radius * g_home_scale)) : g_roam_radius;
}
// native_call() catches handler faults itself, so success is read from native_last_fault().
bool issue_roam(const char* why) {
    g_st.last_roam_task = GetTickCount64();
    if (!native_exists(natives::TASK_WANDER_IN_AREA)) {
        logf("roam: TASK_WANDER_IN_AREA not in this build's native table (%s)", why);
        return false;  // leave the current task alone
    }
    const float radius = roam_radius_now(g_home_roam || strcmp(why, "home") == 0);
    float min_len = (std::min)(2.f, radius * 0.5f);
    natives::clear_tasks(g_st.ped, false);
    natives::task_wander_in_area(g_st.ped, g_st.roam_center, radius, min_len, g_roam_wait_s);
    bool ok = native_last_fault() == 0;
    logf("roam: TASK_WANDER_IN_AREA (%s) center=(%.2f,%.2f,%.2f) radius=%.1f min=%.1f wait=%.1f ok=%d", why,
         g_st.roam_center.x, g_st.roam_center.y, g_st.roam_center.z, radius, min_len, g_roam_wait_s, (int)ok);
    return ok;
}
void roam_failed() {
    if (g_home_roam) {  // nobody asked for it: no reason to leave the pet sitting here
        g_home_roam = false;
        g_home_declined = true;
        apply_follow();
        return;
    }
    // Do not leave the pet in Roaming without a task: fall back to a plain stay.
    logf("roam: wander task failed — falling back to sit");
    pet_cmd_sit();
    overlay_toast(g_set.lang_enum() == Lang::Tr ? "Gezinme çalışmadı" : "Roam failed - staying instead");
}
// --- Homes: places the player marked. The pet roams there by itself and follows again when the player leaves.
constexpr float kHomeRadius = 15.f;
constexpr float kHomeFloor = 5.f;                // height difference that still counts as the same place
constexpr ULONGLONG kHomeSettleMs = 6000;        // at home this long before the pet wanders off

int home_index(Vector3 at, float radius) {
    const std::string& h = g_set.homes;
    int n = 0;
    for (size_t p = 0; p < h.size(); ++n) {
        size_t e = h.find(';', p);
        if (e == std::string::npos) e = h.size();
        float x = 0, y = 0, z = 0;
        if (sscanf(h.substr(p, e - p).c_str(), "%f,%f,%f", &x, &y, &z) == 3) {
            const float dx = at.x - x, dy = at.y - y;
            if (std::sqrt(dx * dx + dy * dy) < radius && std::fabs(at.z - z) < kHomeFloor) return n;
        }
        p = e + 1;
    }
    return -1;
}

// Home roam inside the house: out of its interior for a second and it walks back to where it last was inside, then
// roams on in a smaller circle.
constexpr ULONGLONG kHomeOutMs = 1000;
constexpr ULONGLONG kHomeBackMaxMs = 15000;

void keep_inside() {
    if (!g_home_inside || g_st.mode != Mode::Roaming || g_bed != Bed::None || g_sniffing || g_play || g_rise != Rise::None ||
        g_st.carried)
        return;
    const Vector3 pos = natives::coords(g_st.ped);
    const bool in = natives::interior_of(g_st.ped) == g_home_inside;
    if (g_home_back_at) {
        const bool there = dist3(pos, g_home_last_in) < 1.5f;
        if (!(in || there) && g_script_ms - g_home_back_at < kHomeBackMaxMs) return;
        logf("home: back inside after %.1f s (%s)", (g_script_ms - g_home_back_at) / 1000.0, in ? "in" : there ? "at the spot" : "gave up");
        g_home_back_at = 0;
        g_home_out_since = 0;
        g_home_scale = (std::max)(0.35f, g_home_scale * 0.7f);
        if (!issue_roam("home again")) roam_failed();
        return;
    }
    if (in) {
        g_home_out_since = 0;
        g_home_last_in = pos;
        return;
    }
    if (!g_home_out_since) g_home_out_since = g_script_ms;
    if (g_script_ms - g_home_out_since < kHomeOutMs) return;
    logf("home: went outside (interior %d), walking back in", natives::interior_of(g_st.ped));
    natives::clear_tasks(g_st.ped, false);
    natives::task_go_to_coord(g_st.ped, g_home_last_in, 1.f);
    g_home_back_at = g_script_ms;
}

void tick_home() {
    static ULONGLONG last = 0, since = 0;
    if (g_script_ms - last < 500) return;
    last = g_script_ms;
    if (g_home_roam && g_st.mode != Mode::Roaming) g_home_roam = false;  // any other order or an attack ended it
    Ped player = natives::player_ped();
    if (!alive() || g_set.homes.empty() || !natives::does_exist(player)) {
        since = 0;
        return;
    }
    // A wider circle to leave than to enter, so the pet does not change its mind in the doorway.
    const bool home = !natives::in_any_vehicle(player) &&
                      home_index(natives::coords(player), g_home_roam ? kHomeRadius + 6.f : kHomeRadius) >= 0;
    if (!home) {
        since = 0;
        g_home_declined = false;
        if (g_home_roam) {
            logf("home: player left - follow");
            g_home_roam = false;
            apply_follow();
        }
        return;
    }
    if (!since) since = g_script_ms;
    if (g_home_roam) return keep_inside();
    if (g_home_declined || g_st.mode != Mode::Following || g_op != PetOp::Ready || g_rise != Rise::None) return;
    if (g_script_ms - since < kHomeSettleMs || g_st.carried || g_st.in_vehicle || g_st.veh_hitch || g_st.veh_escort) return;
    if (dist3(natives::coords(g_st.ped), natives::coords(player)) > 10.f) return;  // not here yet
    g_st.roam_center = natives::coords(g_st.ped);
    // Inside the house: it stays in. Out in the yard (no interior): it roams freely.
    g_home_inside = natives::interior_of(player);
    const int32_t pet_in = natives::interior_of(g_st.ped);
    g_home_last_in = pet_in == g_home_inside ? g_st.roam_center : natives::coords(player);
    if (pet_in != g_home_inside) g_st.roam_center = g_home_last_in;
    g_home_scale = 1.f;
    g_home_out_since = g_home_back_at = 0;
    logf("home: player in interior %d, pet in %d%s", g_home_inside, pet_in, g_home_inside ? " - keeps inside" : " - roams freely");
    if (!issue_roam("home")) {
        g_home_declined = true;
        g_home_inside = 0;
        return;
    }
    g_st.mode = Mode::Roaming;
    g_st.far_since = 0;
    g_st.status = tr(g_set.lang_enum(), "status_roaming");
    g_home_roam = true;
    logf("home: roaming");
}

// --- Bedtime. When the player gets into bed (or sits down) at a home, the pet comes, lies down next to it and sleeps until
// the player is up again. A player in bed runs the task of a pose and no longer the one of being on foot.
constexpr int kTaskOnFoot = 16;
constexpr ULONGLONG kBedSettleMs = 1500;
constexpr ULONGLONG kBedWalkMs = 10000;            // not at its spot by then: follows the player instead
constexpr float kBedStep = 0.5f;                    // getting into a bed moves the player 0.7 m or more; poses on the spot do not
constexpr float kBedLeft = 1.5f;                    // moved on while still in a pose: that was no bed
constexpr float kBedNear = 3.f;                    // and lies down this close to them

void tick_bed() {
    static ULONGLONG last = 0, since = 0, at = 0;
    static bool following = false;                 // could not get to its spot
    static bool declined = false;                  // another order in the meantime: leave it at that until the player is up
    static Vector3 bed{};                          // where the player lies
    static Vector3 floor{}, spot{};                // where the player last stood; where the pet goes
    if (g_script_ms - last < 250) return;
    last = g_script_ms;
    const Ped player = natives::player_ped();
    if (!alive() || !natives::does_exist(player)) {
        g_bed = Bed::None;
        since = 0;
        return;
    }
    const Vector3 pos = natives::coords(player);
    const bool posing = natives::is_task_active(player, kTaskPosing) && !natives::is_task_active(player, kTaskOnFoot) &&
                        !natives::in_any_vehicle(player) && home_index(pos, kHomeRadius + 6.f) >= 0;
    if (!posing) {
        since = 0;
        declined = false;
        if (!natives::is_task_active(player, kTaskPosing)) floor = pos;
    } else if (!since) {
        since = g_script_ms;
    }

    if (g_bed != Bed::None) {
        if (g_st.mode != Mode::Staying || g_sit_pose >= 0 || g_sniffing) {  // another order
            logf("bed: another order");
            g_bed = Bed::None;
            declined = posing && g_st.mode != Mode::Following;  // follow: it just comes to bed again
            return;
        }
        const bool moved = posing && dist3(pos, bed) > kBedLeft;
        if (!posing || moved) {
            logf("bed: %s", moved ? "the player moves about, that is no bed" : "the player is up");
            if (moved) declined = true;
            const bool rise = g_bed == Bed::Asleep && can_rise();
            g_bed = Bed::None;
            if (rise) begin_rise(Rise::Follow);
            else apply_follow();
            return;
        }
    }
    if (g_bed == Bed::None) {
        const bool free = g_st.mode == Mode::Following || g_st.mode == Mode::Roaming;
        if (!posing || declined || g_script_ms - since < kBedSettleMs || !free || g_play || g_op != PetOp::Ready ||
            g_st.carried || g_st.in_vehicle || g_st.veh_hitch || g_st.veh_escort ||
            g_set.species_enum() == Species::Alligator)
            return;
        // A little beyond the spot where the player stood, so that it is not in the way when they get up.
        const float dx = floor.x - pos.x, dy = floor.y - pos.y, d = std::hypot(dx, dy);
        if (dist3(floor, pos) < kBedStep) {
            logf("bed: a pose on the spot (%.2f m), no bed", dist3(floor, pos));
            declined = true;
            return;
        }
        bed = pos;
        if (d > 5.f || std::fabs(floor.z - pos.z) > 2.f) {
            spot = pos;  // not known: just near the player
        } else {
            const float k = d > 0.1f ? 0.5f / d : 0.f;
            spot = Vector3::make(floor.x + dx * k, floor.y + dy * k, floor.z);
        }
        const Vector3 side = natives::offset_from_world(player, floor);
        logf("bed: player at (%.2f,%.2f,%.2f) heading %.0f, stood at (%.2f,%.2f,%.2f) from there, pet %.1f m away", pos.x,
             pos.y, pos.z, natives::heading(player), side.x, side.y, side.z, dist3(natives::coords(g_st.ped), spot));
        natives::clear_tasks(g_st.ped, false);
        natives::task_go_to_coord(g_st.ped, spot, 1.f);
        g_st.mode = Mode::Staying;
        g_st.status = tr(g_set.lang_enum(), "status_staying");
        g_sit_pose = -1;
        g_bed = Bed::Going;
        following = false;
        at = g_script_ms;
        return;
    }
    if (g_bed == Bed::Going) {
        const float d = dist3(natives::coords(g_st.ped), spot);
        if (d > 1.4f) {  // it stops about 1 m short
            if (g_script_ms - at < kBedWalkMs) return;
            const float to_player = dist3(natives::coords(g_st.ped), pos);
            if (to_player > kBedNear) {
                if (!following) {
                    logf("bed: not there yet, %.1f m from the player - follows", to_player);
                    natives::clear_tasks(g_st.ped, false);
                    natives::task_follow(g_st.ped, player);
                }
                following = true;
                return;
            }
        }
        const Breed& breed = pet_breed(g_st, g_set);
        const char* pose = breed.species == Species::Cat        ? "ANIMAL_CAT_SLEEP"
                           : breed.size == PetSize::Small ? "ANIMAL_DOG_SLEEP_SMALL"
                                                          : "ANIMAL_DOG_SLEEP";
        natives::clear_tasks(g_st.ped, false);
        natives::start_scenario(g_st.ped, natives::joaat(pose));
        logf("bed: %s, %.1f m from its spot after %.1f s", pose, d, (g_script_ms - at) / 1000.f);
        g_bed = Bed::Asleep;
        at = g_script_ms;
        return;
    }
    if (at && g_script_ms - at > 4000) {
        logf("bed: in the pose=%d", (int)natives::is_task_active(g_st.ped, kTaskPosing));
        at = 0;  // told once
    }
}

// --- Play: fetch. The game has its own (dogs chase a toy the player throws), but it never starts for our pet, with or
// without blocked events, so this does it: watch the player's hand, run to what was thrown, carry it back.
constexpr float kPlayLeaveDist = 60.f;
constexpr float kFetchLeaveDist = 130.f;           // a good throw goes 50 m and more
constexpr uint32_t kGroupSports = 0xDCE4BB7Du;     // joaat("group_sports"): balls, discs
constexpr int kTaskWeaponOut = 445;                // runs while the player has something ready to use or throw
constexpr ULONGLONG kFetchLookMs = 1500;           // no toy found this long after a throw: run the way it went
constexpr ULONGLONG kFetchMaxMs = 45000;
constexpr ULONGLONG kGetUpMs = 700;                // getting up can take 3.5 s: after this it is put on its feet
constexpr float kMouthDist = 1.6f;
uint64_t g_toy_model = 0;
uint32_t g_hand_last = 0;                          // what the player held on the last look
bool g_hand_sporty = false, g_hand_had = false;    // that is a toy; a toy was there on the look before
Entity g_hand{};                                   // the toy in the hand
ULONGLONG g_fetch_at = 0;
Vector3 g_fetch_goal{};                            // where the pet was last sent
Vector3 g_fetch_guess{};                           // a spot in the direction of the throw

void reset_hand() {
    g_getup_at = 0;
    g_excited = false;
    g_excited_wish = 0;
    g_hand_last = 0;
    g_hand_sporty = g_hand_had = false;
    g_hand = {};
    g_toy = {};
    g_fetch = Fetch::None;
}

bool toy_in_mouth() {
    return g_st.ped.valid() && g_toy.valid() && natives::does_exist(g_toy) && natives::is_attached(g_toy) &&
           same_entity(natives::call_entity_entity(0x75A99B7EA928EC77ull, g_toy), g_st.ped);  // GET_ENTITY_ATTACHED_TO
}

Entity g_brought[8]{};  // toys it has brought already: not to be fetched again
int g_brought_n = 0;

bool brought_before(Entity e) {
    for (const Entity& b : g_brought)
        if (same_entity(b, e)) return true;
    return false;
}

void drop_toy() {
    if (toy_in_mouth()) {
        // A thrown weapon that touches the pet as it falls may count as a hit by the player, and the pet turned on the
        // player at every drop: so the two do not collide, and the toy is laid down in front of it.
        natives::set_no_collision_entity(g_toy, g_st.ped, false);
        const Vector3 pet = natives::coords(g_st.ped), f = natives::forward_vector(g_st.ped);
        natives::detach_entity(g_toy, true, true);
        Vector3 at = Vector3::make(pet.x + f.x * 0.9f, pet.y + f.y * 0.9f, pet.z);
        float ground = 0.f;
        if (natives::get_ground_z(Vector3::make(at.x, at.y, at.z + 0.5f), &ground) && std::fabs(ground - pet.z) < 2.f)
            at.z = ground + 0.05f;
        natives::set_coords_no_offset(g_toy, at);
        g_drop_at = g_script_ms;
        g_drop_calms = 0;
        g_brought[g_brought_n++ % 8] = g_toy;
        logf("fetch: toy dropped");
    }
    g_toy = {};
    g_fetch = Fetch::None;
}

void end_play(const char* why) {
    if (!g_play) return;
    drop_toy();
    g_play = false;
    logf("play: off (%s)", why);
}

// Between throws the pet stands and looks at the player. It does not sit: getting up again costs too much time.
void play_settle() {
    g_play_walking = false;
    g_getup_at = 0;
    g_sit_pose = -1;
    if (natives::is_task_active(g_st.ped, kTaskInPose)) natives::leave_scenario(g_st.ped);
    natives::clear_tasks(g_st.ped, false);
    natives::task_turn_to(g_st.ped, natives::player_ped(), -1);
    g_getup_at = g_script_ms;  // it may come from a pose: an order to sit, or an excited one
}

// Out of a pose: politely first. tick_get_up() checks on it and gives the running order again if it had to be forced.
void get_up() {
    natives::leave_scenario(g_st.ped);
    natives::clear_tasks(g_st.ped, false);
    g_getup_at = g_script_ms;
}

void tick_get_up() {
    if (!g_getup_at || g_script_ms - g_getup_at < kGetUpMs) return;
    g_getup_at = 0;
    if (!natives::is_task_active(g_st.ped, kTaskInPose)) return;
    logf("play: still in its pose, put on its feet");
    natives::clear_tasks(g_st.ped, true);
    if (g_fetch == Fetch::Chase) g_fetch_sent = false;
    else if (g_fetch == Fetch::Return || g_play_walking) natives::task_follow(g_st.ped, natives::player_ped());
    else natives::task_turn_to(g_st.ped, natives::player_ped(), -1);
}

void fetch_return(const char* why) {
    logf("fetch: back to the player (%s)", why);
    g_fetch = Fetch::Return;
    g_fetch_at = g_script_ms;
    if (natives::is_task_active(g_st.ped, kTaskInPose)) get_up();
    else natives::clear_tasks(g_st.ped, false);
    natives::task_follow(g_st.ped, natives::player_ped());
}

void take_toy() {
    static const char* const kMouth[] = {"SKEL_Head", "skel_head", "head", "SKEL_Jaw", "FB_Jaw_000"};
    int bone = -1;
    const char* name = "none";
    for (const char* n : kMouth) {
        bone = natives::entity_bone_index_by_name(g_st.ped, natives::joaat(n));
        if (bone >= 0) {
            name = n;
            break;
        }
    }
    const bool small = pet_breed(g_st, g_set).size == PetSize::Small;
    // Without a head bone: in front of the body at head height.
    const Vector3 off = bone >= 0 ? Vector3::make(0.12f, 0.06f, 0.f) : Vector3::make(0.f, small ? 0.25f : 0.5f, small ? 0.1f : 0.25f);
    natives::attach_to_entity(g_toy, g_st.ped, bone >= 0 ? bone : 0, off, Vector3::make(0.f, 0.f, 0.f), false, false, false);
    logf("fetch: took the toy, bone=%s index=%d in_mouth=%d fault=%u", name, bone, (int)toy_in_mouth(), native_last_fault());
}

// Watches the player's hand. True in the moment something sporty leaves it while it was ready to throw; g_toy is then
// the thing that left.
bool toy_thrown(Ped player) {
    const uint32_t held = natives::held_weapon(player);
    if (held != g_hand_last) {
        g_hand_last = held;
        g_hand_sporty = held && natives::weapon_group(held) == kGroupSports;
        logf("fetch: player holds %08X%s", held, g_hand_sporty ? ", a toy" : "");
    }
    const Entity now_in_hand = g_hand_sporty ? natives::held_weapon_entity(player) : Entity{};
    if (now_in_hand.valid() && same_entity(now_in_hand, g_hand)) return false;
    // The hand changed: it is empty, holds something else, or the game put the next toy in it already.
    const Entity left = g_hand;
    const bool had = g_hand_had;
    g_hand = now_in_hand;
    g_hand_had = g_hand_sporty;
    if (g_hand.valid() && natives::does_exist(g_hand)) g_toy_model = natives::get_entity_model(g_hand);
    if (!had || (!left.valid() && held)) return false;
    const bool flew = left.valid() && natives::does_exist(left) && !natives::is_attached(left) &&
                      dist3(natives::coords(left), natives::coords(player)) > 1.5f;
    const bool thrown = flew || (!held && natives::is_task_active(player, kTaskWeaponOut));
    logf("fetch: the toy left the hand, %s (entity known=%d flew=%d)", thrown ? "thrown" : "put away", (int)left.valid(),
         (int)flew);
    if (!thrown) return false;
    drop_toy();  // one it may still be carrying
    g_toy = left;
    return true;
}

// Where the toy is now: the one that was in the hand, else the nearest of its kind that nobody holds.
bool find_toy(Ped player, Vector3& at) {
    auto loose = [&](Entity e) {
        return e.valid() && natives::does_exist(e) && !natives::is_attached(e) &&
               dist3(natives::coords(e), natives::coords(player)) > 1.f;
    };
    if (!loose(g_toy) && g_toy_model) {
        const Entity e = natives::closest_object(g_fetch_guess, 45.f, g_toy_model);
        if (!loose(e) || brought_before(e)) return false;
        if (!same_entity(e, g_toy)) logf("fetch: found a toy of the same kind");
        g_toy = e;
    }
    if (!loose(g_toy)) return false;
    at = natives::coords(g_toy);
    return true;
}

void tick_fetch(Ped player) {
    const Vector3 pet = natives::coords(g_st.ped), me = natives::coords(player);
    const ULONGLONG since = g_script_ms - g_fetch_at;
    if (g_fetch == Fetch::Chase) {
        if (since > kFetchMaxMs) return fetch_return("took too long");
        Vector3 goal{};
        const bool seen = find_toy(player, goal);
        if (seen && dist3(pet, goal) < kMouthDist) {
            take_toy();
            return fetch_return(toy_in_mouth() ? "with the toy" : "could not pick it up");
        }
        if (!seen) {
            if (since < kFetchLookMs) return;
            goal = g_fetch_guess;
            if (dist3(pet, goal) < 2.5f) return fetch_return("found nothing");
        }
        // A toy in the air or rolling moves on: send the pet after it again, but not for every step of it.
        if (!g_fetch_sent || dist3(goal, g_fetch_goal) > 1.5f) {
            natives::task_go_to_coord(g_st.ped, goal, 3.f);
            logf("fetch: run to %s (%.1f,%.1f,%.1f), %.1f m fault=%u", seen ? "the toy" : "where it went", goal.x, goal.y,
                 goal.z, dist3(pet, goal), native_last_fault());
            g_fetch_goal = goal;
            g_fetch_sent = true;
        }
        return;
    }
    if (dist3(pet, me) < 3.5f || since > kFetchMaxMs) {
        logf("fetch: done, %.1f m from the player, toy=%d", dist3(pet, me), (int)toy_in_mouth());
        drop_toy();
        play_settle();
    }
}

// Excited while the player winds up for a throw: it turns to the player and barks, the task (376) that the game's own
// dogs ran in their fetch.
constexpr ULONGLONG kTurnMs = 500;
constexpr ULONGLONG kBarkEveryMs = 2500;
constexpr ULONGLONG kExcitedHoldMs = 2500;  // stays excited this long after the button is let go

void calm_down() {
    g_excited = false;
    g_excited_wish = 0;
}

void excited_start() {
    g_excited = true;
    g_excited_stage = 0;
    g_getup_at = 0;  // it has its own check
    g_excited_at = g_script_ms;
    g_sit_pose = -1;
    g_play_walking = false;
    natives::leave_scenario(g_st.ped);
    natives::clear_tasks(g_st.ped, false);
}

// True while the pet is busy being excited.
bool tick_excited(Ped player) {
    if (pet_breed(g_st, g_set).species != Species::Dog) return false;
    // Winding up: the left button or a controller's aim, with a toy in the hand. The game is in front, else no keys count.
    const bool winding = g_hand_sporty && ((overlay_game_foreground() && (GetAsyncKeyState(VK_LBUTTON) & 0x8000)) ||
                                           natives::free_aiming(natives::player_index()));
    if (winding) g_excited_wish = g_script_ms;
    const bool want = g_hand_sporty && g_excited_wish && g_script_ms < g_excited_wish + kExcitedHoldMs;
    if (!want) {
        if (g_excited) {
            calm_down();
            play_settle();
        }
        return false;
    }
    if (!g_excited) excited_start();
    const ULONGLONG since = g_script_ms - g_excited_at;
    if (g_excited_stage == 0) {
        const bool posing = natives::is_task_active(g_st.ped, kTaskInPose);
        if (posing && since < kGetUpMs) return true;
        if (posing) natives::clear_tasks(g_st.ped, true);
        logf("play: got up after %llu ms%s", since, posing ? ", forced" : "");
        natives::task_turn_to(g_st.ped, player, static_cast<int32_t>(kTurnMs));
        g_excited_stage = 1;
        g_excited_at = g_script_ms;
    } else if (g_excited_stage == 1 && since >= kTurnMs) {
        g_excited_stage = 2;
        g_excited_at = g_script_ms;
        natives::task_bark(g_st.ped, player);
    } else if (g_excited_stage == 2 && since >= kBarkEveryMs) {
        g_excited_at = g_script_ms;
        natives::task_bark(g_st.ped, player);
    }
    return true;
}

void tick_play() {
    static ULONGLONG last = 0;
    if (!g_play || g_script_ms - last < 100) return;
    last = g_script_ms;
    if (!alive() || g_st.mode != Mode::Roaming) return end_play("other mode");
    const Ped player = natives::player_ped();
    const Vector3 me = natives::coords(player);
    const bool driving = natives::in_any_vehicle(player);
    const float d = dist3(natives::coords(g_st.ped), me);
    if (driving || d > (g_fetch == Fetch::None ? kPlayLeaveDist : kFetchLeaveDist)) {
        end_play(driving ? "vehicle" : "player left");
        apply_follow();
        return;
    }
    const bool thrown = toy_thrown(player);
    if (native_last_fault() != 0) {
        end_play("a toy native faulted");
        apply_follow();
        return;
    }
    if (thrown) {
        calm_down();
        const Vector3 f = natives::forward_vector(player);
        g_fetch_guess = Vector3::make(me.x + f.x * 15.f, me.y + f.y * 15.f, me.z);
        g_fetch = Fetch::Chase;
        get_up();
        g_fetch_at = g_script_ms;
        g_fetch_sent = false;
        g_play_walking = false;
        g_sit_pose = -1;
        return;
    }
    tick_get_up();
    if (g_fetch != Fetch::None) {
        tick_fetch(player);
        if (native_last_fault() != 0) {
            end_play("a fetch native faulted");
            apply_follow();
        }
        return;
    }
    if (d < 12.f && tick_excited(player)) return;
    if (d >= 12.f && g_excited) calm_down();
    if (!g_play_walking && d > 12.f) {
        g_play_walking = true;
        g_sit_pose = -1;
        get_up();
        natives::task_follow(g_st.ped, player);
    } else if (g_play_walking && d < 4.f) {
        play_settle();
    }
}

void tick_roam(ULONGLONG now) {
    if (g_st.mode != Mode::Roaming || !alive() || g_st.carried || g_play) return;
    if (g_home_roam && g_home_back_at) return;  // walking back into the house, see tick_home
    ULONGLONG refresh = kRoamRefreshMs + static_cast<ULONGLONG>(g_roam_wait_s * 1000.f);
    if (now - g_st.last_roam_task > refresh) {
        if (!issue_roam("refresh")) roam_failed();
        return;
    }
    // Chased something / got pushed away: walk it back into its area.
    float d = dist3(natives::coords(g_st.ped), g_st.roam_center);
    if (d > roam_radius_now(g_home_roam) * 2.5f && now - g_st.last_roam_task > kRoamStrayRetryMs) {
        logf("roam: strayed %.1fm from center", d);
        if (!issue_roam("stray")) roam_failed();
    }
}
bool target_usable(Entity t, Ped player, const char** why) {
    if (!t.valid()) {
        *why = "invalid handle";
        return false;
    }
    if (!natives::does_exist(t)) {
        *why = "does not exist";
        return false;
    }
    if (natives::is_dead(t)) {
        *why = "dead";
        return false;
    }
    if (same_entity(t, player) || t == player) {
        *why = "is player";
        return false;
    }
    if (same_entity(t, g_st.ped) || t == g_st.ped) {
        *why = "is self";
        return false;
    }
    // Never attack the player's vehicle (or anything that resolves as it).
    __try {
        if (natives::in_any_vehicle(player)) {
            Vehicle pv = natives::vehicle_using(player);
            if (pv.valid() && same_entity(t, pv)) {
                *why = "is player vehicle";
                return false;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    // Never attack another of our tracked pets / orphans.
    for (int i = 0; i < g_orphan_n; i++) {
        if (same_entity(t, g_orphans[i])) {
            *why = "is our pet";
            return false;
        }
    }
    bool is_ped = false;
    __try {
        is_ped = natives::is_entity_a_ped(t);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        is_ped = true;  // allow if probe faults
    }
    if (!is_ped) {
        *why = "not a ped";
        return false;
    }
    return true;
}

constexpr ULONGLONG kAimMemoryMs = 700;    // a reticle that slips off just before the press still counts
constexpr ULONGLONG kAttackBufferMs = 500; // and one that gets there just after it
constexpr float kReticleRange = 45.f;
Entity g_last_aimed{};
ULONGLONG g_last_aimed_at = 0;
ULONGLONG g_attack_wanted_until = 0;
ULONGLONG g_auto_not_before = 0;   // g_script_ms; after a timeout or a safety reset
constexpr ULONGLONG kAutoBackoffMs = 3000;
bool g_auto_attack = false;        // the current attack was started by AutoDefend
ULONGLONG g_auto_started = 0;      // g_script_ms of the last attack order
ULONGLONG g_auto_fight_seen = 0;   // g_script_ms when the auto target was last fighting the player
ULONGLONG g_auto_enemy_seen = 0;   // g_script_ms when anyone was
constexpr float kAutoRange = 30.f;
constexpr ULONGLONG kAutoScanMs = 500;
constexpr ULONGLONG kAutoCalmMs = 5000;      // nobody fighting the player this long: the fight is over
constexpr int kAutoHopelessTries = 3;        // missed tackles before an auto target is swapped for another
constexpr ULONGLONG kAutoGiveUpMs = 15000;   // an auto target that stopped fighting is let go

bool is_animal(Entity e) { return (natives::call_entity_raw(natives::GET_IS_ANIMAL, e) & 0xff) != 0; }

void start_attack(Entity t, const char* src, bool automatic);
int out_of_fight(Entity e);

// Story partners: attacked only when the player really aims at them, never picked as "close enough". Judged by being
// in the player's own relationship group, or having the same (set) relationship to the player as our pet. The plain
// relationship value is 0 for nearly everyone, enemies included: it only means that nothing was set.
bool is_friend(Entity e, Ped player) {
    static bool off = false;  // one of these natives faulted: nobody is picked automatically any more
    if (off) return true;
    const uint32_t mine = natives::get_rel_group(player);
    off |= native_last_fault() != 0;
    const uint32_t theirs = natives::get_rel_group(e);
    off |= native_last_fault() != 0;
    if (off || (mine && theirs == mine)) return true;
    bool ok = false, pet_ok = false;
    const uint32_t v = natives::relationship(e, player, &ok);
    const uint32_t pet = natives::relationship(g_st.ped, player, &pet_ok);
    off = !ok || !pet_ok;
    return off || (v != 0 && v == pet);
}

// The usable ped closest to the middle of the screen. Distances are in screen heights, so a wide screen does not
// matter; people close by are bigger on screen and get more room.
bool closest_to_reticle(Ped player, bool aiming, Entity& out) {
    const char* why = "";
    const Vector3 pc = natives::coords(player);
    float best = 1e9f, best_off = 0.f, best_d = 0.f;
    int seen = 0;
    for (Entity e : natives::nearby_peds(player)) {
        if (!target_usable(e, player, &why)) continue;
        Vector3 at = natives::coords(e);
        const float d = dist3(pc, at);
        if (d > kReticleRange) continue;
        at.z += 0.3f;  // chest
        float x = 0.f, y = 0.f;
        if (!natives::screen_pos(at, &x, &y)) continue;
        ++seen;
        const float dx = (x - 0.5f) * (16.f / 9.f), dy = y - 0.5f;
        const float off = std::sqrt(dx * dx + dy * dy);
        if (off > (aiming ? 0.12f : 0.20f) + 0.6f / std::max(d, 2.f) || is_friend(e, player)) continue;
        const float score = off + d * 0.002f + (is_animal(e) ? 0.1f : 0.f) + (out_of_fight(e) ? 0.1f : 0.f);
        if (score >= best) continue;
        best = score;
        best_off = off;
        best_d = d;
        out = e;
    }
    if (out.valid()) logf("attack: near reticle, off=%.3f at %.1f m, %d peds on screen", best_off, best_d, seen);
    return out.valid();
}

// Every tick: remember who is under the reticle.
void aim_memory_tick() {
    static ULONGLONG last = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - last < 50) return;
    last = now;
    const int idx = natives::player_index();
    Entity t{};
    if (!natives::free_aiming(idx) || !natives::free_aim_target(idx, t) || !natives::is_entity_a_ped(t)) return;
    g_last_aimed = t;
    g_last_aimed_at = now;
}

bool acquire_attack_target(Entity& out, const char** source, bool aimed_only) {
    out = {};
    *source = "none";
    Ped player = natives::player_ped();
    int idx = natives::player_index();
    const char* why = "";

    Entity t{};
    if (natives::free_aiming(idx) && natives::free_aim_target(idx, t)) {
        if (target_usable(t, player, &why)) {
            out = t;
            *source = "free_aim";
            return true;
        }
        logf("attack: free_aim rejected (%s)", why);
    }
    if (natives::player_target(idx, t)) {
        if (target_usable(t, player, &why)) {
            out = t;
            *source = "player_target";
            return true;
        }
        logf("attack: player_target rejected (%s)", why);
    }

    // Not exactly on anyone: whoever was under the reticle a moment ago, else the ped closest to it on screen.
    if (g_last_aimed.valid() && GetTickCount64() - g_last_aimed_at < kAimMemoryMs &&
        target_usable(g_last_aimed, player, &why)) {
        out = g_last_aimed;
        *source = "just_aimed";
        return true;
    }
    if (closest_to_reticle(player, natives::free_aiming(idx), out)) {
        *source = "near_reticle";
        return true;
    }
    if (aimed_only) return false;

    // Numpad 4 only: the nearest person around the player.
    Vector3 at = natives::coords(player);
    float best = kAttackAcquireRange;
    for (Entity e : natives::nearby_peds(player)) {
        if (!target_usable(e, player, &why) || is_animal(e)) continue;
        const float d = dist3(at, natives::coords(e));
        if (d >= best || is_friend(e, player) || out_of_fight(e)) continue;
        best = d;
        out = e;
    }
    if (out.valid()) {
        *source = "nearest";
        return true;
    }
    return false;
}

void arm_pet_for_lethal_combat() {
    if (g_attack_armed) return;
    g_attack_armed = true;
    __try {
        natives::set_ped_combat_ability(g_st.ped, 2);           // high
        natives::set_ped_combat_attributes(g_st.ped, 5, true);  // BF_AlwaysFight
        natives::set_ped_combat_attributes(g_st.ped, 46, true); // can fight armed peds
        natives::set_can_ragdoll(g_st.ped, true);
        natives::set_ai_melee_weapon_damage_modifier(3.5f);
        logf("attack: combat armed ability=2 always_fight=1 melee_mod=3.5");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("attack: combat arm faulted");
    }
}

void issue_attack_tasks(Entity t, bool initial) {
    Vector3 pc = natives::coords(g_st.ped);
    Vector3 tc = natives::coords(t);
    float d = dist3(pc, tc);
    logf("attack: %s target a=%016llX b=%016llX at (%.1f,%.1f,%.1f) dist=%.1f", initial ? "engage" : "reissue",
         (unsigned long long)t.a, (unsigned long long)t.b, tc.x, tc.y, tc.z, d);
    arm_pet_for_lethal_combat();
    natives::clear_tasks(g_st.ped, false);
    // Keep blocking ON so ambient wildlife AI cannot retarget the owner mid-fight.
    natives::set_blocking(g_st.ped, true);
    // Charge (off by default) is a one-shot lunge that ends with the pet having no target at all, so it
    // never gets to a takedown. Game dogs pin people from the regular combat task, which also chases.
    const bool charge = config_get().attack_charge && d > 3.0f;
    logf("attack: %s", charge ? "TASK_COMBAT_ANIMAL_CHARGE_PED" : "TASK_COMBAT_PED");
    natives::task_combat(g_st.ped, t, charge);
    if (charge && native_last_fault() != 0) {
        logf("attack: charge task fault=%u - falling back to TASK_COMBAT_PED", native_last_fault());
        natives::task_combat(g_st.ped, t, false);
    }
    g_st.last_attack_task = GetTickCount64();
}

// The pet's own AI is on this target: leave it alone, restarting the task cancels bites and takedowns.
bool pet_engaged(Entity t) {
    if (!natives::ped_simulated(g_st.ped)) return true;  // not safe to ask, and nothing to restart
    if ((natives::call_entity_raw(natives::GET_PED_IS_GRAPPLING, g_st.ped) & 0xff) != 0) return true;
    return same_entity(natives::get_current_target_for_ped(g_st.ped), t) ||
           same_entity(natives::get_melee_target_for_ped(g_st.ped), t);
}

void tick_attack() {
    if (g_st.mode != Mode::Attacking || !alive()) return;
    ULONGLONG now = GetTickCount64();
    Entity t = g_st.attack_target;
    const char* why = "";
    Ped player = natives::player_ped();
    if (!target_usable(t, player, &why)) {
        logf("attack: target lost (%s) — return to follow", why);
        clear_attack_state();
        g_last_attack_dps = 0;
        g_attack_armed = false;
        apply_follow();
        overlay_toast(tr(g_set.lang_enum(), "status_following"));
        return;
    }
    const Config& cfg = config_get();
    const ULONGLONG limit_ms = cfg.attack_hold ? (ULONGLONG)(cfg.hold_seconds * 1000.f) : kAttackTimeoutMs;
    if (g_st.attack_since && now - g_st.attack_since > limit_ms) {
        logf("attack: timeout %llu ms — return to follow", (unsigned long long)limit_ms);
        g_auto_not_before = g_script_ms + kAutoBackoffMs;
        clear_attack_state();
        g_last_attack_dps = 0;
        g_attack_armed = false;
        apply_follow();
        return;
    }

    float d = dist3(natives::coords(g_st.ped), natives::coords(t));
    const bool in_melee = d <= 1.5f;

    if (g_hold_active) {
        // Player aims at the held target: let it go so the player can finish it.
        Entity aimed{};
        int idx = natives::player_index();
        bool aiming = (natives::free_aiming(idx) &&
                       (natives::free_aiming_at(idx, t) ||
                        (natives::free_aim_target(idx, aimed) && same_entity(aimed, t)))) ||
                      (natives::player_target(idx, aimed) && same_entity(aimed, t));  // lock-on aim
        // Arm only after ~0.5 s off the target, so a reticle slip while still aiming does not count.
        if (aiming) {
            g_hold_not_aiming_since = 0;
        } else if (!g_hold_not_aiming_since) {
            g_hold_not_aiming_since = now;
        } else if (now - g_hold_not_aiming_since >= 500) {
            g_hold_aim_armed = true;
        }
        if (aiming && g_hold_aim_armed && !g_hold_pin_seen && cfg.hold_kill_below > 0) g_hold_player_shoots = true;  // the player's own shots count in full
        if (aiming && g_hold_aim_armed && g_hold_pin_seen && g_hold_protected) {
            // Finish it: only while it is pinned. In a gunfight the player aims at everyone, and that must not
            // cost the pet its tackles.
            g_hold_spare = false;
            hold_drop_protection(t);
            if (same_entity(g_hold_pending, t)) g_hold_pending_due = 0;  // left over from an earlier call-off
            logf("hold: player aims at the pinned target - no longer protected");
            overlay_toast_kind(g_set.lang_enum() == Lang::Tr ? "Hedef serbest" : "Target released - finish it", ToastKind::Danger);
        } else {
            hold_protect_tick(t, d, g_script_ms);
            hold_force_tick(t, d, g_script_ms);
            pin_tick(t, d);
            if (now - g_hold_last_log >= 3000) {
                g_hold_last_log = now;
                logf("hold: holding dist=%.2f health=%d pinned=%d ragdoll=%d", d, natives::get_entity_health(t),
                     (int)g_pin_target.valid(), (int)natives::is_ragdoll(t));
            }
        }
    }

    if (cfg.attack_lethal && in_melee && !g_hold_attack) {
        arm_pet_for_lethal_combat();
        if (!g_last_attack_dps) g_last_attack_dps = now;
        float dt = (float)(now - g_last_attack_dps) / 1000.f;
        if (dt >= 0.05f) {
            float dmg = cfg.attack_dps * dt;
            int before = 0;
            __try {
                before = natives::get_entity_health(t);
                natives::apply_damage_to_ped(t, dmg, true, g_st.ped);
                int after = natives::get_entity_health(t);
                if (after >= before && before > 0) {
                    int next = before - (int)(dmg + 0.5f);
                    if (next < 0) next = 0;
                    natives::set_entity_health(t, next);
                    after = next;
                }
                logf("attack: lethal dps=%.1f dt=%.2f dmg=%.1f health %d -> %d dist=%.2f", cfg.attack_dps, dt, dmg,
                     before, after, d);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                logf("attack: lethal damage faulted");
            }
            g_last_attack_dps = now;
        }
        // In melee + combat: do not reissue every 2s (only if the pet drifts away).
        if (d > 2.2f && now - g_st.last_attack_task >= kAttackReissueMs) issue_attack_tasks(t, false);
    } else {
        g_last_attack_dps = 0;
        // Reissue only after the pet has been off this target for 2 s (lost interest, went for someone
        // else), or is stuck: still far away and not getting closer for 5 s.
        if (d < 8.f || d < g_chase_best - 1.f) {
            g_chase_best = d;
            g_chase_since = now;
        }
        const bool stuck = now - g_chase_since >= 5000;
        // A tackle that was just ordered replaces the combat task: leave it alone for its whole try.
        const bool forcing = hold_forcing(g_script_ms);
        if (forcing || (pet_engaged(t) && !stuck)) {
            g_st.last_attack_task = now;
        } else if ((now - g_st.last_attack_task >= kAttackReissueMs || stuck || (g_force_at && !g_hold_pin_seen)) &&
                   natives::ped_simulated(g_st.ped)) {
            g_force_at = 0;  // a missed tackle order leaves the pet idle: back to fighting without the wait
            if (stuck) logf("attack: stuck %.1f m away - restarting the task", d);
            issue_attack_tasks(t, false);
            g_chase_best = d;
            g_chase_since = now;
        }
    }
}

void start_attack(Entity t, const char* src, bool automatic) {
    if (g_rise != Rise::None) stand_now();
    Vector3 tc = natives::coords(t);
    float d = dist3(natives::coords(g_st.ped), tc);
    logf("attack: acquired via %s a=%016llX b=%016llX coords=(%.1f,%.1f,%.1f) dist=%.1f", src,
         (unsigned long long)t.a, (unsigned long long)t.b, tc.x, tc.y, tc.z, d);

    clear_attack_state();  // drops any previous hold before switching targets
    g_st.attack_target = t;
    g_st.attack_since = GetTickCount64();
    stand_now();
    g_st.mode = Mode::Attacking;
    g_last_attack_dps = 0;
    g_attack_armed = false;
    hold_begin(t);
    issue_attack_tasks(t, true);
    g_chase_best = d;
    g_chase_since = GetTickCount64();

    char buf[128];
    snprintf(buf, sizeof(buf), g_set.lang_enum() == Lang::Tr ? "%s hedefe gidiyor" : "%s engaging target",
             pet_name(g_st, g_set));
    g_st.status = buf;
    overlay_toast(buf);
    g_auto_attack = automatic;
    g_auto_fight_seen = g_script_ms;
    g_auto_started = g_script_ms;
    if (!automatic) g_auto_paused = false;
    bool ok = false;
    const uint32_t rel = natives::relationship(t, natives::player_ped(), &ok);
    logf("attack: target relationship to player=%u ok=%d group=%08X, player's group=%08X", rel, (int)ok,
         natives::get_rel_group(t), natives::get_rel_group(natives::player_ped()));
}

// Picks a target and sends the pet. True when it was sent (or is already on that target).
bool attack_acquire(bool aimed_only) {
    Entity t{};
    const char* src = "none";
    if (!acquire_attack_target(t, &src, aimed_only)) return false;
    g_attack_wanted_until = 0;
    if (g_st.mode == Mode::Attacking && same_entity(t, g_st.attack_target)) {
        g_auto_attack = false;  // picked by the player now
        g_auto_paused = false;
        logf("attack: already on that target");  // a second press must not break up a pin
        return true;
    }
    start_attack(t, src, false);
    return true;
}


void pet_cmd_attack(bool aimed_only) {
    if (!cmds_allowed()) {
        logf("attack: refused — op=%d alive=%d", (int)g_op, (int)alive());
        return;
    }
    if (!g_set.attack_enabled) {
        logf("attack: refused — attack_enabled=0");
        overlay_toast(tr(g_set.lang_enum(), "status_no_target"));
        return;
    }
    if (g_st.carried || g_st.in_vehicle || g_st.veh_hitch || g_st.veh_escort) {
        logf("attack: refused — carried/in_vehicle/hitch/escort");
        return;
    }

    if (attack_acquire(aimed_only)) return;
    if (aimed_only) {
        g_attack_wanted_until = GetTickCount64() + kAttackBufferMs;  // keep looking for a moment
        return;
    }
    logf("attack: no valid target — keep following");
    g_st.status = tr(g_set.lang_enum(), "status_no_target");
    overlay_toast(g_st.status.c_str());
    g_attack_wanted_until = 0;  // nothing to attack: the pet keeps doing what it was told before
}

// By its target, not by IS_PED_IN_COMBAT(e, who): that one can say yes without looking at who.
// Height of the head above the middle of the body: about 0.6 m standing, near 0 lying down. -9 = unknown.
float head_height(Entity e) {
    constexpr int32_t kBoneHead = 31086;
    const int32_t bone = natives::ped_bone_index(e, kBoneHead);
    if (bone <= 0 || native_last_fault() != 0) return -9.f;
    const Vector3 h = natives::world_pos_of_bone(e, bone), c = natives::coords(e);
    if (native_last_fault() != 0 || dist3(h, c) > 1.5f) return -9.f;  // not this ped's head
    return h.z - c.z;
}

// Why a living ped is out of the fight, as bits for the log. Decisive: 2 writhing, 4 knocked out, 8 cuffed, 16 lying
// down. Only logged: 1 "fatally injured", which in this engine can just mean low health, and the pet's own tackle
// puts people at low health. 0 = still up.
int out_bits(Entity e) {
    if (!natives::ped_simulated(e)) return 0;
    auto flag = [&](uint64_t id) { return (natives::call_entity_raw(id, e) & 0xff) != 0; };
    const float head = is_animal(e) ? -9.f : head_height(e);
    return (flag(natives::IS_PED_FATALLY_INJURED) ? 1 : 0) | (flag(natives::IS_PED_IN_WRITHE) ? 2 : 0) |
           (flag(natives::WAS_PED_KNOCKED_OUT) ? 4 : 0) | (flag(natives::IS_PED_CUFFED) ? 8 : 0) |
           (head > -5.f && head < 0.2f ? 16 : 0);
}
int out_of_fight(Entity e) { return out_bits(e) & ~1; }

// Auto targets on which the tackles never took: left alone for a while.
struct AutoSkip {
    Entity ped{};
    ULONGLONG until = 0;
};
AutoSkip g_auto_skips[6];
int g_auto_skip_next = 0;

bool auto_skipped(Entity e, ULONGLONG now) {
    for (const AutoSkip& k : g_auto_skips)
        if (now < k.until && same_entity(e, k.ped)) return true;
    return false;
}

bool fights(Entity e, Ped who) {
    return same_entity(natives::get_current_target_for_ped(e), who) ||
           same_entity(natives::get_melee_target_for_ped(e), who);
}

void auto_spare(Entity e) {  // not again by itself for 20 s; an attack order still works
    g_auto_skips[g_auto_skip_next] = {e, g_script_ms + 20000};
    g_auto_skip_next = (g_auto_skip_next + 1) % 6;
}

// AutoDefend: with no target of its own, the pet goes for the closest ped that is fighting the player.
void auto_defend_tick() {
    static ULONGLONG last = 0;
    const ULONGLONG now = g_script_ms;
    if (g_auto_backoff) {
        g_auto_backoff = false;
        g_auto_not_before = now + kAutoBackoffMs;
    }
    if (!config_get().auto_defend || !g_set.attack_enabled || !alive() || now - last < kAutoScanMs) return;
    last = now;
    Ped player = natives::player_ped();
    if (!natives::does_exist(player) || natives::is_dead(player)) return;
    if (g_st.mode == Mode::Attacking) {
        if (!g_auto_attack) return;
        Entity t = g_st.attack_target;
        if (!g_hold_pin_seen && natives::does_exist(t) && natives::ped_simulated(t)) {
            // Down for a second, so that a stumble does not count. No skip entry: it may get up and fight on.
            static ULONGLONG up_at = 0;
            const int out = out_of_fight(t);
            if (!out || now - g_auto_started < 1000) up_at = now;
            const bool hopeless = g_force_tries >= kAutoHopelessTries && !hold_forcing(now);
            if (hopeless || now - up_at >= 1000) {
                logf("auto: leaving this target (out=%d, %d tackle tries)", out, g_force_tries);
                if (hopeless) {
                    g_auto_skips[g_auto_skip_next] = {t, now + 20000};
                    g_auto_skip_next = (g_auto_skip_next + 1) % 6;
                }
                apply_follow();
                return;
            }
        }
        if ((g_hold_active && g_hold_pin_seen) || (natives::does_exist(t) && (fights(t, player) || fights(t, g_st.ped))))
            g_auto_fight_seen = now;  // a pinned target fights nobody, but the pet is not done with it
        else if (now - g_auto_fight_seen > kAutoGiveUpMs) {
            logf("auto: target stopped fighting - back to follow");
            apply_follow();
        }
        return;
    }
    if ((g_st.mode != Mode::Following && !g_home_roam && !g_sniffing) || g_attack_wanted_until) return;
    if (g_op != PetOp::Ready || g_st.carried || g_st.in_vehicle || g_st.veh_hitch || g_st.veh_escort) return;
    if (natives::in_any_vehicle(player)) return;
    // Closest first, so the more expensive questions are asked about as few peds as possible.
    const Vector3 at = natives::coords(player);
    std::vector<std::pair<float, Entity>> close_by;
    for (Entity e : natives::nearby_peds(player)) {
        if (!natives::does_exist(e)) continue;
        const float d = dist3(at, natives::coords(e));
        if (d < kAutoRange) close_by.push_back({d, e});
    }
    std::sort(close_by.begin(), close_by.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    const char* why = "";
    Entity enemy{};
    int asked = 0;
    for (const auto& [d, e] : close_by) {
        if (!target_usable(e, player, &why) || natives::in_any_vehicle(e)) continue;
        if (++asked > 24) break;
        if (!fights(e, player) || is_friend(e, player)) continue;
        if (auto_skipped(e, now) || out_of_fight(e)) continue;
        enemy = e;
        break;
    }
    if (enemy.valid()) g_auto_enemy_seen = now;
    static ULONGLONG told = 0;
    if (asked && now - told > 5000) {  // what the scan sees, to check it against what is going on
        told = now;
        int combat = 0, at_player = 0;
        std::string who;
        for (const auto& [d, e] : close_by) {
            if (!natives::does_exist(e) || !natives::ped_simulated(e)) continue;
            combat += natives::is_ped_in_combat(e, player);
            const bool at = fights(e, player);
            at_player += at;
            if (!at) continue;
            char b[112];  // a ped that is down but shows out=0 here is one the checks above miss
            snprintf(b, sizeof(b), " [%.1fm hp=%d out=%d head=%.2f ragdoll=%d dead=%d]", d, natives::get_entity_health(e),
                     out_bits(e), head_height(e), (int)natives::is_ragdoll(e), (int)natives::is_dead(e));
            if (who.size() < 600) who += b;
        }
        if (combat || at_player) {
            logf("auto: player's own head height %.2f (standing = reference)", head_height(player));
            logf("auto: %d near, %d in combat, %d targeting the player, paused=%d wait=%lld ms, picked=%d%s",
                 (int)close_by.size(), combat, at_player, (int)g_auto_paused,
                 (long long)(now < g_auto_not_before ? g_auto_not_before - now : 0), (int)enemy.valid(), who.c_str());
        }
    }
    if (g_auto_paused) {
        if (now - g_auto_enemy_seen > kAutoCalmMs) g_auto_paused = false;
        return;
    }
    if (enemy.valid() && now >= g_auto_not_before) start_attack(enemy, "auto_defend", true);
}

// Any other order from the player: forget a pending attack press and stay out of the current fight.
// A pet told to stay sits in a pose, and needs up to 3.5 s to get out of it by itself: the next order puts it on its feet.
void stand_now() {
    if (!alive() || (g_st.mode != Mode::Staying && g_rise == Rise::None) || !natives::is_task_active(g_st.ped, kTaskInPose)) return;
    g_rise = Rise::None;
    natives::clear_tasks(g_st.ped, true);
    g_sit_pose = -1;
}

void player_called_off() {
    end_play("order");
    g_attack_wanted_until = 0;
    g_auto_paused = true;
    g_home_declined = true;  // has no effect away from home: cleared there
    g_home_roam = false;
    g_auto_enemy_seen = g_script_ms;
}

// A press that found nobody goes on looking for kAttackBufferMs.
void attack_wanted_tick() {
    if (!g_attack_wanted_until) return;
    static ULONGLONG last = 0;
    const ULONGLONG now = GetTickCount64();
    if (!cmds_allowed() || g_st.carried || g_st.in_vehicle || g_st.veh_hitch || g_st.veh_escort) {
        g_attack_wanted_until = 0;
    } else if (now >= g_attack_wanted_until) {
        g_attack_wanted_until = 0;
        logf("attack: nobody near the reticle, ignored");
        overlay_toast(tr(g_set.lang_enum(), "status_no_target"));
    } else if (now - last >= 60) {
        last = now;
        attack_acquire(true);
    }
}
bool pet_lethal() { return g_lethal; }

bool pet_at_home() { return home_index(natives::coords(natives::player_ped()), kHomeRadius) >= 0; }

void pet_toggle_home() {
    const Vector3 at = natives::coords(natives::player_ped());
    if (native_last_fault() != 0) return;
    const int i = home_index(at, kHomeRadius);
    if (i >= 0) {
        size_t p = 0;
        for (int k = 0; k < i; ++k) p = g_set.homes.find(';', p) + 1;
        const size_t e = g_set.homes.find(';', p);
        g_set.homes.erase(p, e == std::string::npos ? std::string::npos : e - p + 1);
        if (!g_set.homes.empty() && g_set.homes.back() == ';') g_set.homes.pop_back();
    } else {
        char b[64];
        snprintf(b, sizeof(b), "%.1f,%.1f,%.1f", at.x, at.y, at.z);
        if (!g_set.homes.empty()) g_set.homes += ';';
        g_set.homes += b;
        g_home_declined = false;
    }
    logf("home: %s at (%.1f,%.1f,%.1f), homes=\"%s\"", i >= 0 ? "removed" : "added", at.x, at.y, at.z, g_set.homes.c_str());
    pet_save_now();
    overlay_toast(tr(g_set.lang_enum(), i >= 0 ? "home_gone" : "home_set"));
}

// Numpad 5: play fetch, with a flying disc in the player's hand. Again while playing: another disc. Any other order ends it.
void pet_cmd_play() {
    const bool tr_lang = g_set.lang_enum() == Lang::Tr;
    if (natives::in_any_vehicle(natives::player_ped())) {
        logf("play: refused, player in a vehicle");
        return;
    }
    if (!g_play) {
        pet_cmd_roam();  // checks that there is a pet free to play, and lets go of the last order
        if (!alive() || g_st.mode != Mode::Roaming) return;
        g_play = true;
        reset_hand();
        play_settle();
        logf("play: on");
    }
    const bool disc = give_weapon(natives::player_ped(), natives::joaat("weapon_sports_flying_disc"));
    if (tr_lang) overlay_toast(disc ? "Oyun: diski at" : "Oyun: açık, disk yok");
    else overlay_toast(disc ? "Play: throw the disc" : "Play: on, but no disc");
}

void pet_toggle_lethal() {
    g_lethal = !g_lethal;
    logf("lethal: %s", g_lethal ? "ON" : "off");
    overlay_toast_kind(g_lethal ? "Lethal tackles: ON" : "Lethal tackles: off", g_lethal ? ToastKind::Danger : ToastKind::Normal);
}

// --- Health. A hurt dog limps, and nothing healed it but a new one (feeding and petting only raised the needs). Now
// feeding heals it fully, petting by a quarter, and it gets better by itself when there has been no fight for a while.
// The game was seen to let an "invincible" pet get hurt (48 of 116), so the flag is also given again every few seconds.
ULONGLONG g_hurt_at = 0;  // g_script_ms of its last loss of health

void heal(float part, const char* why) {
    if (!alive()) return;
    const int max = natives::get_entity_max_health(g_st.ped), hp = natives::get_entity_health(g_st.ped);
    if (max <= 0 || hp >= max) return;
    const int to = (std::min)(max, hp + static_cast<int>(max * part + 0.5f));
    natives::set_entity_health(g_st.ped, to);
    logf("health: %d -> %d of %d (%s)", hp, natives::get_entity_health(g_st.ped), max, why);
}

void tick_health() {
    static ULONGLONG last = 0;
    static int before = -1;
    static Ped before_for{};
    if (g_script_ms - last < 1000 || !alive()) return;
    last = g_script_ms;
    if (g_set.invincible) natives::set_invincible(g_st.ped, true);
    const int hp = natives::get_entity_health(g_st.ped), max = natives::get_entity_max_health(g_st.ped);
    if (!same_entity(before_for, g_st.ped)) before = hp;  // a new pet
    before_for = g_st.ped;
    if (hp < before) {
        g_hurt_at = g_script_ms;
        logf("health: hurt, %d -> %d of %d", before, hp, max);
    }
    before = hp;
    if (max > 0 && hp < max && g_st.mode != Mode::Attacking && g_script_ms - g_hurt_at > 10000) {
        natives::set_entity_health(g_st.ped, (std::min)(max, hp + (std::max)(1, max / 30)));  // about 30 s to full
        before = natives::get_entity_health(g_st.ped);
    }
}

// --- Quiet. The game's dog barks at everything it sees. Its barks are ambient speech: one gets through every
// IdleBarkSeconds and the rest are hushed. A fight, a find and fetch always bark.
void tick_quiet() {
    static ULONGLONG last = 0, barked = 0, refreshed = 0;
    static bool muted = false, was_playing = false;
    static Ped for_ped{};
    if (g_script_ms - last < 100) return;
    last = g_script_ms;
    if (!alive()) {  // dismissed: a ped that lingers is not left muted
        if (muted && natives::does_exist(for_ped)) natives::stop_speaking(for_ped, false);
        muted = false;
        return;
    }
    if (!same_entity(for_ped, g_st.ped)) {  // a new pet starts out allowed to talk
        for_ped = g_st.ped;
        muted = was_playing = false;
        barked = refreshed = 0;
    }
    const ULONGLONG every = static_cast<ULONGLONG>(config_get().idle_bark_s) * 1000;
    const bool free = every == 0 || g_st.mode == Mode::Attacking || g_sniffing || g_excited;
    const bool playing = natives::speech_playing(g_st.ped);
    if (playing && !was_playing) {
        const uint32_t what = natives::last_speech(g_st.ped);
        if (free || barked == 0 || g_script_ms - barked >= every) {
            if (!free) barked = g_script_ms;
            logf("quiet: bark %08X let through%s", what, free ? " (busy)" : "");
        } else {
            natives::stop_speech(g_st.ped);
            logf("quiet: bark %08X hushed, %llu s since the last", what, (g_script_ms - barked) / 1000);
        }
    }
    was_playing = playing;
    const bool mute = !free && barked != 0 && g_script_ms - barked < every;
    if (mute != muted || (muted && g_script_ms - refreshed > 2000)) {
        natives::stop_speaking(g_st.ped, mute);
        muted = mute;
        refreshed = g_script_ms;
    }
}

void pet_apply_invincible() {
    if (alive()) natives::set_invincible(g_st.ped, g_set.invincible);
}

bool pet_hurt() {
    if (!alive()) return false;
    const int max = natives::get_entity_max_health(g_st.ped);
    return max > 0 && natives::get_entity_health(g_st.ped) * 2 < max;
}

void pet_cmd_feed() {
    if (!cmds_allowed()) return;
    auto now = GetTickCount64();
    if (now - g_st.last_feed < 8000) return;
    g_st.last_feed = now;
    g_set.hunger = (std::min)(100.f, g_set.hunger + 35.f);
    g_set.affection = (std::min)(100.f, g_set.affection + 5.f);
    heal(1.f, "fed");
    g_st.status = tr(g_set.lang_enum(), "status_fed");
    overlay_toast(g_st.status.c_str());
    g_dirty = true;
}
void pet_cmd_pet() {
    if (!cmds_allowed() || g_st.carried) return;
    auto now = GetTickCount64();
    if (now - g_st.last_pet < 5000) return;
    auto a = natives::coords(natives::player_ped());
    auto b = natives::coords(g_st.ped);
    if (dist3(a, b) > 3.5f) return;
    g_st.last_pet = now;
    g_set.affection = (std::min)(100.f, g_set.affection + 20.f);
    heal(0.25f, "petted");
    g_st.status = tr(g_set.lang_enum(), "status_petted");
    overlay_toast(g_st.status.c_str());
    g_dirty = true;
}

// --- Looks: one per breed, remembered.
uint32_t saved_look(const std::string& breed) {
    const size_t p = (";" + g_set.looks).find(";" + breed + "=");
    if (p == std::string::npos) return 0;
    return static_cast<uint32_t>(std::strtoul(g_set.looks.c_str() + p + breed.size() + 1, nullptr, 16));
}

void save_look(const std::string& breed, uint32_t look) {
    std::string rest;
    for (size_t p = 0; p < g_set.looks.size();) {
        size_t e = g_set.looks.find(';', p);
        if (e == std::string::npos) e = g_set.looks.size();
        const std::string one = g_set.looks.substr(p, e - p);
        if (!one.empty() && one.rfind(breed + "=", 0) != 0) rest += one + ";";
        p = e + 1;
    }
    char b[16];
    snprintf(b, sizeof(b), "=%08X", look);
    g_set.looks = rest + breed + b;
    g_dirty = true;
}

int look_index(const std::vector<uint32_t>& all, uint32_t look) {
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i] == look) return static_cast<int>(i);
    return -1;
}

uint32_t g_look_asked = 0;  // the look last asked for

void tick_look() {
    look_tick();
    if (!alive() || g_op != PetOp::Ready || look_busy()) return;
    const std::string breed = pet_breed(g_st, g_set).id;
    if (natives::get_entity_model(g_st.ped) != pet_breed(g_st, g_set).hash64) return;  // the menu is on another breed
    const std::vector<uint32_t>& all = looks_of(breed.c_str());
    if (all.empty()) return;
    if (look_index(all, saved_look(breed)) < 0) save_look(breed, all[0]);  // a pet keeps one look: start with the first
    const uint32_t want = saved_look(breed);
    const bool fresh = !same_entity(g_look_for, g_st.ped);
    if (fresh && GetTickCount64() - g_ready_at < 700) return;
    if (!fresh && want == g_look_asked) return;
    // What the game says it wears is an id of its own for every pet, so it can't be compared with the table.
    if (wear_look(g_st.ped, want)) logf("look: %s gets %08X (%d of %d)", breed.c_str(), want, look_index(all, want) + 1, (int)all.size());
    g_look_for = g_st.ped;
    g_look_asked = want;
}

void pet_look_step(int dir) {
    const std::string breed = pet_breed(g_st, g_set).id;
    const std::vector<uint32_t>& all = looks_of(breed.c_str());
    if (all.empty()) return;
    const int n = static_cast<int>(all.size()), i = look_index(all, saved_look(breed));
    const uint32_t look = all[i < 0 ? 0 : (i + dir + n) % n];
    save_look(breed, look);
    logf("look: %s -> %08X", breed.c_str(), look);
}

void pet_look_label(char* out, size_t n) {
    const std::string breed = pet_breed(g_st, g_set).id;
    const std::vector<uint32_t>& all = looks_of(breed.c_str());
    const int i = look_index(all, saved_look(breed));
    if (i < 0) snprintf(out, n, "- / %d", (int)all.size());
    else snprintf(out, n, "%d / %d", i + 1, (int)all.size());
}

void pet_cmd_roam() {
    player_called_off();
    stand_now();
    if (!cmds_allowed() || g_st.in_vehicle || g_st.veh_hitch || g_st.veh_escort) {
        logf("roam: refused op=%d alive=%d veh=%d", (int)g_op, (int)alive(), (int)g_st.in_vehicle);
        return;
    }
    if (g_st.carried) drop_carry("roam cmd");
    clear_attack_state();
    restore_safe_combat_defaults(g_st.ped);  // roaming is long-lived: drop attack-mode combat settings
    g_st.veh_attempts = 0;
    g_st.veh = Vehicle{};
    g_st.roam_center = natives::coords(g_st.ped);
    if (!issue_roam("command")) {
        roam_failed();
        return;
    }
    g_st.mode = Mode::Roaming;
    g_st.far_since = 0;
    g_st.status = tr(g_set.lang_enum(), "status_roaming");
    overlay_toast(g_st.status.c_str());
}

void pet_cmd_carry() {
    g_home_declined = true;
    if (!cmds_allowed()) {
        logf("pet carry: refused op=%d alive=%d", (int)g_op, (int)alive());
        return;
    }
    if (g_st.carried || g_st.mode == Mode::Carried) {
        drop_carry("toggle");
        return;
    }
    // If player is about to/in vehicle, drop is handled by vehicle tick after attach skip.
    start_carry();
}

bool pet_ops_locked() { return ops_locked(); }
bool pet_ops_ready() { return g_op == PetOp::Ready; }

void tick_pet_op_machine() {
    ULONGLONG now = GetTickCount64();
    if (g_op == PetOp::Dismissing) {
        g_dismiss_frames++;
        set_wait_status();

        // Frame 0 = begin_dismiss_op already ran clear_tasks/mission. Next tick: unpin + delete.
        if (!g_dismiss_deleted && g_dismiss_frames > kDismissDeleteDelayFrames) {
            Ped del = g_dismiss_watch;
            if (spawn_live_pinned()) {
                logi("pet dismiss: unpin live handle=0x%08X before delete",
                     (unsigned)spawn_live_pin_handle());
                spawn_unpin_live();
            }
            if (del.valid()) {
                logi("pet dismiss: before DELETE_ENTITY a=%016llX b=%016llX",
                     (unsigned long long)del.a, (unsigned long long)del.b);
                __try {
                    // Mission already set in begin_dismiss_op — delete only.
                    natives::delete_entity(del);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                    logi("pet dismiss: DELETE_ENTITY faulted — orphan watch");
                    orphan_push(g_dismiss_watch);
                }
            }
            g_dismiss_deleted = true;
            g_dismiss_gone_streak = 0;
            logi("pet dismiss: delete issued — waiting EXISTS=0 for %d frames",
                 kDismissGoneConfirmFrames);
        }

        bool gone = !g_dismiss_watch.valid();
        if (!gone) {
            __try {
                gone = !natives::does_exist(g_dismiss_watch);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                gone = true;
            }
        }
        if (g_dismiss_deleted) {
            if (gone)
                g_dismiss_gone_streak++;
            else
                g_dismiss_gone_streak = 0;
        }

        const bool confirmed_gone =
            g_dismiss_deleted && g_dismiss_gone_streak >= kDismissGoneConfirmFrames;
        const bool timed_out = now - g_dismiss_started >= kDismissGoneTimeoutMs;
        if (confirmed_gone || timed_out) {
            logi("pet dismiss settled gone_streak=%d deleted=%d waited=%llu ms — cooldown %llu ms",
                 g_dismiss_gone_streak, (int)g_dismiss_deleted,
                 (unsigned long long)(now - g_dismiss_started), (unsigned long long)kOpCooldownMs);
            // Belt-and-suspenders: never leave a live pin across cooldown.
            spawn_unpin_live();
            g_dismiss_watch = {};
            g_dismiss_deleted = false;
            g_dismiss_gone_streak = 0;
            orphan_cleanup();
            g_op = PetOp::Cooldown;
            g_cooldown_until = now + kOpCooldownMs;
            g_st.mode = Mode::Dismissed;
            set_wait_status();
        }
        return;
    }
    if (g_op == PetOp::Cooldown) {
        set_wait_status();
        if (now >= g_cooldown_until) {
            logi("pet op -> Idle (cooldown done)");
            g_op = PetOp::Idle;
            g_st.mode = Mode::Dismissed;
            g_st.status = tr(g_set.lang_enum(), "status_dismissed");
        }
    }
}

// --- Sniffing. A dog that follows the player finds drugs that lie around: it goes there, sniffs and barks until the
// player has come. (ANIMAL_DOG_HOWL never starts for our pet, with or without a break before it.)
// The game only tells the closest object of a model, so it is asked from a few points around the player.
enum class Sniff { None, Searching, Going, Sniffing, Telling };
Sniff g_sniff = Sniff::None;
constexpr float kSniffRange = 20.f;       // from the player
constexpr float kSniffSame = 2.5f;        // drugs this close to a find belong to it: one pile, not the next room
constexpr ULONGLONG kSniffWalkMs = 20000;  // a way round through a door takes a while
constexpr ULONGLONG kSniffStartMs = 5000;  // to get up and find the way before standing still counts
constexpr ULONGLONG kSniffMs = 3500;
constexpr ULONGLONG kTellMs = 3000;       // of barking, at least
constexpr ULONGLONG kTellMaxMs = 300000;  // the player does not come
constexpr float kTellNear = 4.f;          // the player has come
constexpr ULONGLONG kSniffAgainMs = 20000; // called off or could not get there
constexpr ULONGLONG kDoorAgainMs = 60000;  // told from outside, through a door or wall
struct Find {
    Vector3 at;
    ULONGLONG until;  // g_script_ms; not looked at again before
};
Find g_finds[32]{};
int g_find_count = 0;

void remember_find(Vector3 at, ULONGLONG for_ms) {
    g_finds[g_find_count++ % 32] = {at, for_ms ? g_script_ms + for_ms : ~0ull};
}

bool found_before(Vector3 at) {
    for (int i = 0; i < (std::min)(g_find_count, 32); ++i)
        if (g_script_ms < g_finds[i].until && dist3(g_finds[i].at, at) < kSniffSame) return true;
    return false;
}

// The game only lists up to 256 objects in a volume; around a busy place a big one is cut short, so it is asked in parts.
const Drug* find_drug(Vector3 me, float range, Vector3& at, Entity& what) {
    const Drug* best = nullptr;
    float best_d = range;
    static std::vector<Entity> objects;
    const float part = (std::min)(range, 10.f);
    std::vector<Vector3> centres{me};
    if (range > part)
        for (const auto& [x, y] : {std::pair{part, 0.f}, {-part, 0.f}, {0.f, part}, {0.f, -part}})
            centres.push_back(Vector3::make(me.x + x, me.y + y, me.z));
    for (const Vector3& c : centres) {
        if (!natives::objects_near(c, part, objects)) {
            static bool told = false;
            if (!told) logf("sniff: the game would not list objects");
            told = true;
            return nullptr;
        }
        for (const Entity& e : objects) {
            const uint64_t model = natives::get_entity_model(e);
            for (const Drug& d : kDrugs) {
                if (d.model != model || natives::is_attached(e)) continue;
                const Vector3 p = natives::coords(e);
                const float away = dist3(p, me);
                if (away >= best_d || std::fabs(p.z - me.z) > 4.f || found_before(p)) continue;
                best = &d;
                best_d = away;
                at = p;
                what = e;
            }
        }
    }
    return best;
}

// Search, on order: the dog runs along two circles around the place where the player gave it and smells what is near it.
// The first find ends it: drugs are rarely spread out.
constexpr int kSearchInner = 4, kSearchPoints = 12;
constexpr float kSearchSmell = 10.f;           // from the dog
constexpr ULONGLONG kSearchPointMs = 9000;
bool g_searching = false;                      // also while it is busy with a find
Vector3 g_search_at{};
float g_search_heading = 0.f;
int g_search_point = 0;
ULONGLONG g_search_since = 0, g_search_nearer = 0;
float g_search_closest = 0.f;

Vector3 search_point(int i) {
    const bool inner = i < kSearchInner;
    const float r = config_get().search_radius * (inner ? 0.4f : 0.9f);
    const float turn = inner ? i * 90.f : (i - kSearchInner) * 45.f;
    const float a = (g_search_heading + turn) * 3.14159265f / 180.f;
    return Vector3::make(g_search_at.x - std::sin(a) * r, g_search_at.y + std::cos(a) * r, g_search_at.z);
}

void search_go() {
    natives::clear_tasks(g_st.ped, false);
    natives::task_go_to_coord(g_st.ped, search_point(g_search_point), 3.f);
    g_search_since = g_search_nearer = g_script_ms;
    g_search_closest = 1e9f;
}

void search_toast(const char* en, const char* tur) {
    char b[128];
    snprintf(b, sizeof(b), g_set.lang_enum() == Lang::Tr ? tur : en, pet_name(g_st, g_set));
    overlay_toast_kind(b, ToastKind::Drugs, 4000);
}

void pet_cmd_search() {
    if (g_searching) {  // again: enough
        logf("search: called off");
        pet_cmd_follow();
        return;
    }
    if (!cmds_allowed() || g_st.carried || g_st.in_vehicle || g_st.veh_hitch || g_st.veh_escort ||
        g_set.species_enum() != Species::Dog) {
        logf("search: refused op=%d alive=%d", (int)g_op, (int)alive());
        return;
    }
    player_called_off();
    g_auto_paused = false;  // it still defends the player
    stand_now();
    const Ped player = natives::player_ped();
    clear_attack_state();
    g_search_at = natives::coords(player);
    g_search_heading = natives::heading(player);
    g_search_point = 0;
    g_find_count = 0;  // what it has told before counts again
    g_searching = g_sniffing = true;
    g_sniff = Sniff::Searching;
    g_sit_pose = -1;
    g_st.mode = Mode::Staying;  // nothing else sends it anywhere meanwhile
    g_st.status = tr(g_set.lang_enum(), "status_staying");
    logf("search: %.0f m around (%.2f,%.2f,%.2f)", config_get().search_radius, g_search_at.x, g_search_at.y, g_search_at.z);
    search_toast("%s is searching", "%s arıyor");
    search_go();
}

// What the pet is sniffing out. Only tick_sniff writes it; pet_sniff_info reads it for the HUD.
const Drug* g_sniff_drug = nullptr;

void tick_sniff() {
    static ULONGLONG last = 0, since = 0;
    static Vector3 spot{}, walk_to{};  // the drugs; where the dog can stand next to them
    // (the drugs' kind is g_sniff_drug, at file scope so that pet_sniff_info can read it)
    static Entity drug_at{};           // the drugs' object: the way to it is the game's to find
    static float closest = 0.f;        // how near it came, and when it last came nearer or moved on
    static ULONGLONG nearer_at = 0;
    static Vector3 moved_from{};       // where it was when it last moved on
    static bool retried = false;       // stood still once and was sent again
    static int tell_step = -1;         // -1 getting up, then the ways to tell in turn
    static bool tell_seen = false;
    static bool outside = false;       // something is in the way: tells from there
    const bool busy = g_sniff != Sniff::None;
    if (g_script_ms - last < (busy ? 200u : 1500u)) return;
    last = g_script_ms;
    const Ped player = natives::player_ped();
    auto end = [&](const char* why, bool follow) {
        logf("sniff: %s", why);
        if (g_sniff == Sniff::Going || g_sniff == Sniff::Sniffing) remember_find(spot, kSniffAgainMs);  // not told: try later
        if (g_searching && follow && (g_sniff == Sniff::Going || g_sniff == Sniff::Sniffing)) {  // not told: on with the search
            g_sniff = Sniff::Searching;
            natives::clear_tasks(g_st.ped, true);
            search_go();
            return;
        }
        g_sniff = Sniff::None;
        g_sniffing = g_searching = false;
        if (follow && can_rise()) {
            begin_rise(Rise::Follow);
        } else if (follow) {
            natives::clear_tasks(g_st.ped, true);
            apply_follow();
        }
    };
    if (!alive() || !natives::does_exist(player)) {
        if (busy) end("no pet or player", false);
        return;
    }
    auto start = [&] {
        logf("sniff: %s at (%.2f,%.2f,%.2f), %.1f m from the pet", g_sniff_drug->name, spot.x, spot.y, spot.z,
             dist3(natives::coords(g_st.ped), spot));
        // Drugs on a table or shelf are off the walkable ground, and the dog did not move at all when sent there: it goes
        // to the nearest walkable point instead.
        walk_to = spot;
        Vector3 safe{};
        bool on_ground = false;
        __try {
            on_ground = natives::get_safe_coord(spot, true, &safe, 16);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            on_ground = false;
        }
        if (on_ground && dist3(safe, spot) < 4.f) walk_to = safe;
        logf("sniff: walks to (%.2f,%.2f,%.2f), %.1f m from the drugs%s", walk_to.x, walk_to.y, walk_to.z, dist3(walk_to, spot),
             on_ground ? "" : " (no walkable point found)");
        natives::clear_tasks(g_st.ped, false);
        // Up to the object itself, stopping a metre short: the game finds a way to a thing on a shelf, not to the
        // point it sits at.
        if (drug_at.valid() && natives::does_exist(drug_at) && !natives::is_attached(drug_at))
            natives::task_go_to_entity(g_st.ped, drug_at, 1.f, 2.f);
        else natives::task_go_to_coord(g_st.ped, walk_to, 2.f);
        g_st.mode = Mode::Staying;  // nothing else sends it anywhere meanwhile
        g_st.status = tr(g_set.lang_enum(), "status_staying");
        g_sit_pose = -1;
        g_sniff = Sniff::Going;
        g_sniffing = true;
        since = nearer_at = g_script_ms;
        closest = 1e9f;
        moved_from = natives::coords(g_st.ped);
        retried = false;
        outside = false;
    };
    if (!busy) {
        if (!g_set.sniff || g_st.mode != Mode::Following || g_op != PetOp::Ready || g_play || g_st.carried || g_st.in_vehicle ||
            g_st.veh_hitch || g_st.veh_escort || g_attack_wanted_until || g_set.species_enum() != Species::Dog ||
            natives::in_any_vehicle(player) || dist3(natives::coords(g_st.ped), natives::coords(player)) > 25.f)
            return;
        g_sniff_drug = find_drug(natives::coords(player), kSniffRange, spot, drug_at);
        if (g_sniff_drug) start();
        return;
    }
    if (g_st.mode != Mode::Staying || g_sit_pose >= 0) return end("another order or a fight", false);
    const bool left = natives::in_any_vehicle(player) ||
                      dist3(natives::coords(player), g_searching ? g_search_at : spot) > (g_searching ? config_get().search_radius + 30.f : 35.f);
    if (left) {
        g_searching = false;
        return end("the player left", true);
    }
    if (g_sniff == Sniff::Searching) {
        const Vector3 is = natives::coords(g_st.ped), to = search_point(g_search_point);
        static ULONGLONG smelled = 0;  // the object list is not cheap: twice a second is enough at a run
        if (g_script_ms - smelled >= 500) {
            smelled = g_script_ms;
            g_sniff_drug = find_drug(is, kSearchSmell, spot, drug_at);
            if (g_sniff_drug) return start();
        }
        const float d = std::hypot(is.x - to.x, is.y - to.y);
        if (d < g_search_closest - 0.3f) {
            g_search_closest = d;
            g_search_nearer = g_script_ms;
        }
        if (d > 2.f && g_script_ms - g_search_nearer < 2000 && g_script_ms - g_search_since < kSearchPointMs) return;
        logf("search: point %d of %d, %.1f m from it", g_search_point + 1, kSearchPoints, d);
        if (++g_search_point < kSearchPoints) return search_go();
        search_toast("%s found nothing", "%s bir şey bulamadı");
        return end("search over, nothing found", true);
    }
    const ULONGLONG t = g_script_ms - since;
    if (g_sniff == Sniff::Going) {
        const Vector3 is = natives::coords(g_st.ped);
        const float d = std::hypot(is.x - spot.x, is.y - spot.y);  // it may lie on a table
        const float to_walk = std::hypot(is.x - walk_to.x, is.y - walk_to.y);
        if (to_walk < closest - 0.3f) {
            closest = to_walk;
            nearer_at = g_script_ms;
        }
        // A way round a wall or through a door takes it away from the drugs for a while: only standing still is stuck.
        if (dist3(is, moved_from) > 0.5f) {
            moved_from = is;
            nearer_at = g_script_ms;
        }
        // Getting up from a pose and finding the way take a few seconds: no standing still counts before that.
        const bool stuck = t > kSniffStartMs && g_script_ms - nearer_at > 2500;
        if (d > 1.6f && to_walk > 1.f && !stuck && t < kSniffWalkMs) return;
        if (stuck && !retried && d > 1.6f && t < kSniffWalkMs) {  // once more before it gives up
            retried = true;
            nearer_at = g_script_ms;
            logf("sniff: stood still %.1f m from it, sent again", d);
            natives::clear_tasks(g_st.ped, false);
            if (drug_at.valid() && natives::does_exist(drug_at) && !natives::is_attached(drug_at))
                natives::task_go_to_entity(g_st.ped, drug_at, 1.f, 2.f);
            else natives::task_go_to_coord(g_st.ped, walk_to, 2.f);
            return;
        }
        if (d > 9.f) return end("cannot get there", true);
        outside = d > 3.f && to_walk > 1.5f;  // stood where it could get to: that is as close as it goes
        const bool small = pet_breed(g_st, g_set).size == PetSize::Small;
        natives::clear_tasks(g_st.ped, false);
        natives::start_scenario(g_st.ped, natives::joaat(small ? "ANIMAL_DOG_SNIFF_GROUND_SMALL" : "ANIMAL_DOG_SNIFF_GROUND"));
        logf("sniff: %s, %.1f m from it after %.1f s", outside ? "something is in the way" : "there", d, t / 1000.f);
        g_sniff = Sniff::Sniffing;
        since = g_script_ms;
    } else if (g_sniff == Sniff::Sniffing) {
        if (t < kSniffMs) return;
        logf("sniff: in the pose=%d, now tells the player", (int)natives::is_task_active(g_st.ped, kTaskPosing));
        natives::clear_tasks(g_st.ped, true);
        tell_step = -1;
        tell_seen = false;
        char b[128];
        snprintf(b, sizeof(b), g_set.lang_enum() == Lang::Tr ? (outside ? "%s uyuşturucu kokusu aldı: %s" : "%s uyuşturucu buldu: %s")
                                                  : (outside ? "%s smells drugs: %s" : "%s found drugs: %s"),
                 pet_name(g_st, g_set), g_sniff_drug->name);
        overlay_toast_kind(b, ToastKind::Drugs, 6000);
        remember_find(spot, outside ? kDoorAgainMs : 0);
        g_sniff = Sniff::Telling;
        since = g_script_ms;
    } else {
        // Each is given time to start, and the one that does is held for kTellMs. Not every breed may have every pose.
        static const char* const kTell[] = {"ANIMAL_DOG_BARK_UP", "ANIMAL_DOG_BARK_GROUND"};
        const bool posing = natives::is_task_active(g_st.ped, kTaskPosing);
        if (tell_step < 0) {
            if (t < 500) return;  // out of the sniffing pose first
        } else if (tell_step < 2) {
            if (posing && !tell_seen) {
                tell_seen = true;
                since = g_script_ms;
                logf("sniff: %s works", kTell[tell_step]);
                return;
            }
            if (tell_seen) {
                const bool here = dist3(natives::coords(player), natives::coords(g_st.ped)) < kTellNear;
                if (!posing) end("done, the pose ended by itself", true);
                else if (t >= kTellMs && here) end("done, the player has come", true);
                else if (t >= kTellMaxMs) end("done, the player did not come", true);
                return;
            }
            if (t < 2500) return;
            logf("sniff: %s did not start, scenario task=%d", kTell[tell_step],
                 (int)natives::is_task_active(g_st.ped, kTaskInPose));
            natives::clear_tasks(g_st.ped, false);
        } else {
            if (t >= 2500) end("done", true);
            return;
        }
        ++tell_step;
        since = g_script_ms;
        if (tell_step < 2) natives::start_scenario(g_st.ped, natives::joaat(kTell[tell_step]));
        else natives::task_bark(g_st.ped, player);
    }
}

// Where the pet is from the player, as the HUD tells it: metres, and ahead/behind/left/right of the camera.
// dir: 0 ahead, 1 behind, 2 left, 3 right.
static void sniff_where(float* metres, int* dir) {
    const Vector3 me = natives::coords(natives::player_ped()), it = natives::coords(g_st.ped);
    const float dx = it.x - me.x, dy = it.y - me.y, d = std::hypot(dx, dy);
    const float a = natives::camera_heading() * 3.14159265f / 180.f;
    const Vector3 f = Vector3::make(-std::sin(a), std::cos(a), 0.f);
    const float ahead = dx * f.x + dy * f.y, right = dx * f.y - dy * f.x;
    *metres = d;
    *dir = std::fabs(ahead) >= std::fabs(right) ? (ahead > 0 ? 0 : 1) : (right > 0 ? 3 : 2);
}

// For the log and the old card: what it does and where it is, seen from the camera. Empty = nothing special.
void pet_sniff_label(char* out, size_t n) {
    out[0] = 0;
    if (g_sniff == Sniff::None || !alive()) return;
    const bool tur = g_set.lang_enum() == Lang::Tr;
    const char* what = g_sniff == Sniff::Telling ? (tur ? "Buldu" : "Found it") : g_sniff == Sniff::Searching ? (tur ? "Arıyor" : "Searching")
                                                                                : (tur ? "Koku aldı" : "On a scent");
    float d = 0.f;
    int dir = 0;
    sniff_where(&d, &dir);
    static const char* kWhere[2][4] = {{"ahead", "behind", "left", "right"}, {"önde", "arkada", "solda", "sağda"}};
    snprintf(out, n, "%s: %.0f m, %s", what, d, kWhere[tur ? 1 : 0][dir]);
}

// --- Read-only views for the HUD (no behaviour here). ---

bool pet_sniff_info(int* phase, float* metres, int* dir, const char** drug) {
    *phase = 0;
    *metres = 0.f;
    *dir = 0;
    *drug = nullptr;
    if (g_sniff == Sniff::None || !alive()) return false;
    *phase = g_sniff == Sniff::Searching ? 1 : g_sniff == Sniff::Telling ? 3 : 2;
    sniff_where(metres, dir);
    if (*phase >= 2 && g_sniff_drug) *drug = g_sniff_drug->name;  // while searching there is no find yet
    return true;
}

int pet_defend_state() {
    if (!g_set.attack_enabled) return 2;                           // never attacks, not even on command
    if (!config_get().auto_defend || g_auto_paused) return 1;      // passive: switched off, or called off for this fight
    return 0;                                                      // defends the player by itself
}

float pet_health_fraction() {
    if (!alive()) return 1.f;
    const int max = natives::get_entity_max_health(g_st.ped);
    if (max <= 0) return 1.f;
    const float f = static_cast<float>(natives::get_entity_health(g_st.ped)) / static_cast<float>(max);
    return f < 0.f ? 0.f : f > 1.f ? 1.f : f;
}

// Spawn on boot: summons the pet once per game start, as soon as the player is on foot and has begun to walk. A player who
// exists is not enough: that is also true behind the loading screen and the title menu.
bool g_boot_done = false;
void tick_boot() {
    static ULONGLONG since = 0;
    static Vector3 from{};
    if (g_boot_done) return;
    if (!g_set.spawn_on_boot) {
        since = 0;
        return;
    }
    const auto player = natives::player_ped();
    if (!player.valid() || !natives::does_exist(player) || natives::is_dead(player) || !natives::in_game() ||
        natives::in_any_vehicle(player) || !breed_model_available(pet_breed(g_st, g_set))) {
        since = 0;
        return;
    }
    const Vector3 at = natives::coords(player);
    if (!since) {
        since = g_script_ms;
        from = at;
    }
    const float d = dist3(at, from);
    if (d > 30.f) since = 0;  // put somewhere else by the game
    if (!since || g_script_ms - since < 3000 || d < 0.5f) return;
    g_boot_done = true;
    logf("boot: summoning the pet");
    pet_summon_or_dismiss();
}

void pet_tick() {
    give_weapon_tick();
    tick_look();
    static ULONGLONG last_tick = 0;
    const ULONGLONG tick = GetTickCount64();
    if (last_tick) g_script_ms += std::min<ULONGLONG>(tick - last_tick, 250);
    else g_script_ms = 1;
    last_tick = tick;
    watch_tick();  // read-only observer; runs in every pet state
    if (g_op != PetOp::Idle) g_boot_done = true;  // the player was faster: never bring back a pet they sent away
    tick_pet_op_machine();
    hold_retry_pending();
    pin_retry_pending();
    aim_memory_tick();
    attack_wanted_tick();
    auto_defend_tick();

    if (g_op == PetOp::Dismissing || g_op == PetOp::Cooldown) {
        // Hold the lock — no AI / follow / attack / teleport while settling.
        return;
    }

    if (g_op == PetOp::Spawning || g_st.mode == Mode::Spawning || spawn_busy()) {
        if (g_op != PetOp::Spawning) g_op = PetOp::Spawning;
        Ped out{};
        int r = spawn_tick(&out);
        if (r == 1) {
            finish_spawn_ok(out);
        } else if (r < 0) {
            if (try_next_fallback()) {
                // stay Spawning
            } else {
                spawn_cancel();
                g_op = PetOp::Cooldown;
                g_cooldown_until = GetTickCount64() + kOpCooldownMs;
                g_st.mode = Mode::Dismissed;
                g_st.status = tr(g_set.lang_enum(), "status_spawn_fail");
                overlay_toast(g_st.status.c_str());
                g_want_human = false;
                g_fallback_idx = -1;
            }
        }
        return;
    }

    if (g_op == PetOp::Ready) {
        // Validate full (a,b) each tick before any native on the pet.
        if (g_st.ped.valid() && !alive()) {
            logf("pet: handle invalid/dead — begin dismiss");
            begin_dismiss_op("dead/invalid tick");
            return;
        }
    } else if (g_op == PetOp::Idle) {
        tick_boot();
        return;
    }

    auto now = GetTickCount64();
    if (!g_st.last_need) g_st.last_need = now;
    float dt = (now - g_st.last_need) / 1000.f;
    if (dt >= 1.f) {
        g_st.last_need = now;
        if (g_st.mode != Mode::Dismissed) {
            g_set.hunger = (std::max)(0.f, g_set.hunger - dt / 12.f);
            g_set.affection = (std::max)(0.f, g_set.affection - dt / 20.f);
        }
    }

    if (!alive()) return;

    // Auto-drop carry when player enters a vehicle, then seat the pet.
    if (g_st.carried) {
        auto player = natives::player_ped();
        if (player.valid() && natives::in_any_vehicle(player)) {
            logf("pet carry: auto-drop — player entered vehicle");
            drop_carry("player vehicle");
            if (g_set.vehicle_passenger) {
                auto veh = natives::vehicle_using(player);
                if (veh.valid()) try_enter_vehicle(veh);
            }
        }
    }

    // Owner-safety first: wildlife AI must never be allowed to keep the player as a target.
    guard_owner_safety();
    if (alive() && now - g_last_befriend > 4000) befriend_owner(g_st.ped);

    tick_attack();
    tick_vehicle();
    tick_teleport();
    tick_sit();
    tick_ride();
    tick_health();
    tick_quiet();
    tick_rise();
    tick_bed();
    tick_sniff();
    tick_home();
    tick_play();
    tick_roam(now);

    if (g_st.mode == Mode::Following && alive() && !g_st.in_vehicle && !g_st.carried && !g_st.veh_hitch &&
        !g_st.veh_escort && now - g_st.last_follow > 8000)
        apply_follow();
}

}  // namespace cp
