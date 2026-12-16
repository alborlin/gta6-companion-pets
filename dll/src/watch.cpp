#include "cp_watch.h"
#include "cp_breeds.h"
#include "cp_config.h"
#include "cp_invoker.h"
#include "cp_log.h"
#include "cp_natives.h"
#include "cp_overlay.h"
#include "cp_pet.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace cp {
namespace {

constexpr ULONGLONG kSampleMs = 200;
constexpr ULONGLONG kFullLogMs = 2000;
constexpr ULONGLONG kMaxWatchMs = 10 * 60 * 1000;
constexpr ULONGLONG kAutoScanMs = 500;
constexpr ULONGLONG kAutoIdleStopMs = 15000;  // auto-started watch ends after this long without fighting
constexpr float kDogRange = 40.f;
constexpr int kTaskScanMax = 600;  // GET_IS_TASK_ACTIVE ids 0..599

bool g_on = false;
bool g_task_fault = false;  // GET_IS_TASK_ACTIVE faulted: stop scanning (each fault is logged by the invoker)
Entity g_ped{};
ULONGLONG g_started = 0, g_last_sample = 0, g_last_full = 0;
std::string g_last_line;
std::vector<int> g_tasks, g_victim_tasks;
Entity g_victim{};
bool g_traits_logged = false;
bool g_auto_off = false;  // a fault turned WatchAuto off for this session
bool g_auto = false;  // this watch was started by WatchAuto
ULONGLONG g_auto_after = 0, g_last_auto_scan = 0, g_last_active = 0;

float dist(Vector3 a, Vector3 b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

bool same(Entity a, Entity b) { return a.valid() && b.valid() && a.a == b.a && a.b == b.b; }

std::vector<int> active_tasks(Ped p) {
    std::vector<int> v;
    if (g_task_fault) return v;
    for (int i = 0; i < kTaskScanMax; ++i) {
        bool on = natives::is_task_active(p, i);
        if (native_last_fault() != 0) {
            logf("watch: GET_IS_TASK_ACTIVE fault=%u at id %d - task scan off for this watch", native_last_fault(), i);
            g_task_fault = true;
            v.clear();
            return v;
        }
        if (on) v.push_back(i);
    }
    return v;
}

std::string list(const std::vector<int>& v) {
    std::string s;
    for (int t : v) s += (s.empty() ? "" : ",") + std::to_string(t);
    return s.empty() ? "-" : s;
}

// Logs which tasks started and stopped since the last sample, then the full set.
void log_task_change(const char* who, const std::vector<int>& before, const std::vector<int>& now) {
    if (before == now) return;
    std::string plus, minus;
    for (int t : now) {
        bool had = false;
        for (int b : before) had |= b == t;
        if (!had) plus += " +" + std::to_string(t);
    }
    for (int b : before) {
        bool has = false;
        for (int t : now) has |= b == t;
        if (!has) minus += " -" + std::to_string(b);
    }
    logf("watch: %s tasks%s%s now [%s]", who, plus.c_str(), minus.c_str(), list(now).c_str());
}

const char* who_is(Entity e) {
    if (!e.valid()) return "none";
    if (same(e, natives::player_ped())) return "PLAYER";
    if (same(e, pet_state().ped)) return "OUR_PET";
    return "ped";
}

std::string describe(Entity e) {
    char b[160];
    snprintf(b, sizeof(b), "%s model=%016llX animal=%d", who_is(e), (unsigned long long)natives::get_entity_model(e),
             (int)(natives::call_entity_raw(natives::GET_IS_ANIMAL, e) & 0xff));
    return b;
}

bool is_dog(Entity e) {
    uint64_t m = natives::get_entity_model(e);
    for (const Breed& b : breeds_dogs())
        if (b.hash64 == m) return true;
    return false;
}

bool raw_bool(uint64_t id, Entity e) { return (natives::call_entity_raw(id, e) & 0xff) != 0; }

// 2 = dog, 1 = another animal, 0 = not a candidate.
int candidate(Entity e, Ped player) {
    if (!e.valid() || same(e, player) || same(e, pet_state().ped)) return 0;
    if (!natives::does_exist(e) || !natives::is_entity_a_ped(e) || natives::is_dead(e)) return 0;
    int kind = is_dog(e) ? 2 : raw_bool(natives::GET_IS_ANIMAL, e) ? 1 : 0;
    return kind && natives::ped_simulated(e) ? kind : 0;
}

bool fighting(Entity e) {
    return raw_bool(natives::IS_PED_IN_MELEE_COMBAT, e) || raw_bool(natives::GET_PED_IS_GRAPPLING, e) ||
           natives::get_melee_target_for_ped(e).valid() || natives::get_current_target_for_ped(e).valid();
}

void stop(const char* why) {
    if (!g_on) return;
    g_on = false;
    logf("watch: stopped (%s) after %.1f s", why, (GetTickCount64() - g_started) / 1000.0);
    overlay_toast("Watch: stopped");
}

std::string set_bits(uint64_t native, Entity e, int count) {
    std::vector<int> v;
    for (int i = 0; i < count; ++i) {
        bool on = natives::entity_int_bool(native, e, i);
        if (native_last_fault() != 0) return "fault/missing at " + std::to_string(i) + " after [" + list(v) + "]";
        if (on) v.push_back(i);
    }
    return list(v);
}

// How this ped is set up to fight, once per watch when it first has a target: to compare a game dog with ours.
void log_traits(Entity e) {
    logf("watch: traits %s movement=%d range=%d relgroup=%08X personality=%08X", who_is(e),
         (int32_t)natives::call_entity_raw(natives::GET_PED_COMBAT_MOVEMENT, e),
         (int32_t)natives::call_entity_raw(natives::GET_PED_COMBAT_RANGE, e), natives::get_rel_group(e),
         (uint32_t)natives::call_entity_raw(natives::GET_PED_INTERACTION_PERSONALITY, e));
    logf("watch: traits combat attributes [%s]", set_bits(natives::GET_PED_COMBAT_ATTRIBUTE, e, 200).c_str());
    logf("watch: traits config flags [%s]", set_bits(natives::GET_PED_CONFIG_FLAG, e, 800).c_str());
}

// --- Toys and poses. A toy is known from the moment the player or the animal carries it; from then on it is followed,
// so the log shows who has it, how far it is from the animal, and when it changes hands.
constexpr uint64_t FIRST_CARRIED_ENTITY = 0xB0D3D66927F932D5ull;     // _GET_FIRST_ENTITY_PED_IS_CARRYING
constexpr uint64_t ENTITY_ATTACHED_TO = 0x75A99B7EA928EC77ull;       // GET_ENTITY_ATTACHED_TO
constexpr uint64_t CARRIABLE_STATE = 0x3C9102249E6EBDF6ull;          // GET_CARRIABLE_ENTITY_STATE
constexpr uint64_t ITEM_INTERACTION_STATE = 0x390A1492955C235Dull;   // GET_ITEM_INTERACTION_STATE
constexpr uint64_t ITEM_INTERACTION_ID = 0x442FF77C7FBBDA3Bull;      // GET_ITEM_INTERACTION_ITEM_ID(ped, bool)
constexpr uint64_t SCENARIO_TYPE_IN_USE = 0xAA78625DD2FA8E44ull;     // _GET_SCENARIO_POINT_TYPE_PED_IS_USING
constexpr uint64_t HELD_WEAPON = 0xA8FED2547BDA3A0Full;             // _GET_PED_CURRENT_HELD_WEAPON: a toy may be a throwable
Entity g_toy{};
std::string g_toy_line;
std::vector<int> g_player_tasks;
bool g_toy_off = false;  // one of these natives faulted: leave them alone for this session

uint32_t item_id(Ped p) {
    native_init(ITEM_INTERACTION_ID);
    native_push64(p.a);
    native_push64(p.b);
    native_push64(1);
    const uint64_t* r = native_call();
    return r ? static_cast<uint32_t>(*r) : 0;
}

void sample_toy(Ped animal, Ped player) {
    if (g_toy_off) return;
    uint32_t fault = 0;
    auto ent = [&](uint64_t id, Entity e) {
        Entity v = natives::call_entity_entity(id, e);
        fault |= native_last_fault();
        return v;
    };
    auto u32 = [&](uint64_t id, Entity e) {
        uint32_t v = static_cast<uint32_t>(natives::call_entity_raw(id, e));
        fault |= native_last_fault();
        return v;
    };
    const Entity by_player = ent(FIRST_CARRIED_ENTITY, player), by_animal = ent(FIRST_CARRIED_ENTITY, animal);
    const Entity seen = by_animal.valid() ? by_animal : by_player;
    if (seen.valid() && !same(seen, g_toy) && natives::does_exist(seen)) {
        g_toy = seen;
        logf("watch: toy model=%016llX carried by %s a=%016llX b=%016llX",
             (unsigned long long)natives::get_entity_model(seen), by_animal.valid() ? "WATCHED" : "PLAYER",
             (unsigned long long)seen.a, (unsigned long long)seen.b);
    }
    if (g_toy.valid() && !natives::does_exist(g_toy)) {
        logf("watch: toy gone");
        g_toy = {};
    }
    char b[320];
    int n = snprintf(b, sizeof(b), "scenario=%08X held(player)=%08X item(animal)=%08X item(player)=%08X/%08X", u32(SCENARIO_TYPE_IN_USE, animal), u32(HELD_WEAPON, player),
                     u32(ITEM_INTERACTION_STATE, animal), u32(ITEM_INTERACTION_STATE, player), item_id(player));
    fault |= native_last_fault();
    float from_animal = -1.f, from_player = -1.f;
    if (g_toy.valid()) {
        const Entity on = ent(ENTITY_ATTACHED_TO, g_toy);
        const Vector3 at = natives::coords(g_toy);
        from_animal = dist(at, natives::coords(animal));
        from_player = dist(at, natives::coords(player));
        snprintf(b + n, sizeof(b) - n, " toy on=%s state=%08X", same(on, animal) ? "WATCHED" : who_is(on),
                 u32(CARRIABLE_STATE, g_toy));
    }
    if (fault) {
        logf("watch: a toy native faulted (%u) - toys are not logged for this session", fault);
        g_toy_off = true;
        return;
    }
    static ULONGLONG last = 0;
    const ULONGLONG now = GetTickCount64();
    if (b != g_toy_line || (g_toy.valid() && now - last >= 1000)) {
        logf("watch: %s, toy %.1f m from animal, %.1f m from player", b, from_animal, from_player);
        g_toy_line = b;
        last = now;
    }
    std::vector<int> t = active_tasks(player);
    log_task_change("player", g_player_tasks, t);
    g_player_tasks = t;
}

void sample(ULONGLONG now) {
    Entity p = g_ped;
    if (!natives::does_exist(p)) return stop("ped gone");
    if (!natives::ped_simulated(p)) return stop("ped is being streamed out");
    Vector3 pc = natives::coords(p);
    Ped player = natives::player_ped();
    auto u8 = [&](uint64_t id, Entity e) { return (int)(natives::call_entity_raw(id, e) & 0xff); };

    Entity melee = natives::get_melee_target_for_ped(p);
    uint32_t fault = native_last_fault();
    Entity target = natives::get_current_target_for_ped(p);
    if (fault != 0 || native_last_fault() != 0) {
        g_auto_off = true;
        return stop("a target native faulted - WatchAuto off for this session");
    }
    Entity victim = melee.valid() ? melee : target;
    if (!victim.valid() && same(natives::call_entity_entity(natives::GET_PED_GRAPPLER, player), p)) victim = player;
    if (victim.valid() || fighting(p)) g_last_active = now;
    if (victim.valid() && !g_traits_logged) {
        g_traits_logged = true;
        log_traits(p);
    }
    if (g_auto && now - g_last_active > kAutoIdleStopMs) return stop("no fight for 15 s");
    uint32_t style = (uint32_t)natives::call_entity_raw(natives::GET_PED_GRAPPLE_STYLE, p);
    int32_t gstate = (int32_t)natives::call_entity_raw(natives::GET_PED_GRAPPLE_STATE, p);

    char line[512];
    int n = snprintf(line, sizeof(line),
                     "hp=%d dead=%d ragdoll=%d melee=%d grappling=%d grappled=%d gstate=%d gstyle=%08X target=%s",
                     natives::get_entity_health(p), (int)natives::is_dead(p), (int)natives::is_ragdoll(p),
                     u8(natives::IS_PED_IN_MELEE_COMBAT, p), u8(natives::GET_PED_IS_GRAPPLING, p),
                     u8(natives::GET_PED_IS_BEING_GRAPPLED, p), gstate, style, who_is(victim));
    if (victim.valid() && natives::does_exist(victim) && n > 0 && n < (int)sizeof(line)) {
        Entity grappler = natives::call_entity_entity(natives::GET_PED_GRAPPLER, victim);
        snprintf(line + n, sizeof(line) - n,
                 " | victim hp=%d dead=%d ragdoll=%d grappled=%d gstate=%d gstyle=%08X grappler=%s",
                 natives::get_entity_health(victim), (int)natives::is_dead(victim), (int)natives::is_ragdoll(victim),
                 u8(natives::GET_PED_IS_BEING_GRAPPLED, victim),
                 (int32_t)natives::call_entity_raw(natives::GET_PED_GRAPPLE_STATE, victim),
                 (uint32_t)natives::call_entity_raw(natives::GET_PED_GRAPPLE_STYLE, victim),
                 same(grappler, p) ? "WATCHED" : who_is(grappler));
    }
    // Distances are logged but not compared, so movement alone doesn't log a line every sample.
    float vd = victim.valid() ? dist(pc, natives::coords(victim)) : -1.f;
    std::string s = line;
    if (s != g_last_line || now - g_last_full >= kFullLogMs) {
        logf("watch: %.1f m from player, %.1f m from target | %s", dist(pc, natives::coords(player)), vd, s.c_str());
        g_last_line = s;
        g_last_full = now;
    }

    std::vector<int> t = active_tasks(p);
    log_task_change("watched", g_tasks, t);
    g_tasks = t;
    sample_toy(p, player);

    if (!same(victim, g_victim)) {
        if (victim.valid()) logf("watch: new target %s", describe(victim).c_str());
        g_victim = victim;
        g_victim_tasks.clear();
    }
    if (victim.valid() && natives::does_exist(victim)) {
        std::vector<int> vt = active_tasks(victim);
        log_task_change("victim", g_victim_tasks, vt);
        g_victim_tasks = vt;
    }
}

bool targets(Entity e, Entity who) {
    return same(natives::get_melee_target_for_ped(e), who) || same(natives::get_current_target_for_ped(e), who);
}

// The game animal to watch; never our own pet. By key: whoever holds the player, else the nearest dog, else
// the nearest other animal. attackers_only (WatchAuto): any animal holding or going for the player, else a
// dog in a fight; every candidate is tested, so an idle dog closer by can't hide the attacker.
bool find_game_dog(Ped player, bool attackers_only, Entity& out, const char** src) {
    Entity g = natives::call_entity_entity(natives::GET_PED_GRAPPLER, player);
    if (candidate(g, player)) {
        out = g;
        *src = "holding the player";
        return true;
    }
    Vector3 pc = natives::coords(player);
    std::vector<Entity> peds = natives::nearby_peds(player);
    Entity close{};
    if (natives::get_closest_ped(pc, kDogRange, close)) peds.push_back(close);
    int best_rank = 0;
    float best = kDogRange;
    for (Entity e : peds) {
        int rank = candidate(e, player);  // 2 dog, 1 other animal
        if (!rank) continue;
        float d = dist(pc, natives::coords(e));
        if (d > kDogRange) continue;
        const char* what = rank == 2 ? "nearest dog" : "nearest animal";
        if (targets(e, player)) {
            rank = 3;
            what = "attacking the player";
        } else if (attackers_only) {
            if (rank != 2 || !fighting(e)) continue;
            what = "dog in a fight";
        }
        if (rank < best_rank || (rank == best_rank && d >= best)) continue;
        best_rank = rank;
        best = d;
        out = e;
        *src = what;
    }
    return best_rank != 0;
}

void begin(Entity t, const char* src, bool automatic) {
    // A missing native reads as 0 and would look like real data: say which ones are there.
    const uint64_t ids[] = {natives::GET_IS_ANIMAL, natives::IS_PED_IN_MELEE_COMBAT, natives::GET_PED_IS_GRAPPLING,
                            natives::GET_PED_IS_BEING_GRAPPLED, natives::GET_PED_GRAPPLE_STATE,
                            natives::GET_PED_GRAPPLE_STYLE, natives::GET_PED_GRAPPLER, natives::GET_IS_TASK_ACTIVE};
    char have[64] = {};
    for (int i = 0; i < 8; ++i) have[i] = native_exists(ids[i]) ? '1' : '0';
    logf("watch: natives present (animal,melee,grappling,grappled,gstate,gstyle,grappler,task) = %s", have);
    g_task_fault = false;
    g_traits_logged = false;
    g_ped = t;
    g_auto = automatic;
    g_last_active = GetTickCount64();
    g_on = true;
    g_started = GetTickCount64();
    g_last_sample = g_last_full = 0;
    g_last_line.clear();
    g_tasks.clear();
    g_victim_tasks.clear();
    g_player_tasks.clear();
    g_toy = {};
    g_toy_line.clear();
    g_victim = {};
    logf("watch: started on %s (%s) a=%016llX b=%016llX", describe(t).c_str(), src, (unsigned long long)t.a,
         (unsigned long long)t.b);
    log_traits(t);  // to compare a game dog with ours
    g_traits_logged = true;
    overlay_toast("Watch: on (Num . to stop)");
}

void start_watch() {
    int idx = natives::player_index();
    Ped player = natives::player_ped();
    Entity t{};
    const char* src = "aimed";
    if ((natives::free_aiming(idx) && natives::free_aim_target(idx, t) && natives::is_entity_a_ped(t)) ||
        (natives::player_target(idx, t) && natives::is_entity_a_ped(t)))
        return begin(t, src, false);
    t = {};
    if (pet_alive(pet_state())) return begin(pet_state().ped, "our pet", false);
    if (find_game_dog(player, false, t, &src)) return begin(t, src, false);
    logf("watch: no dog or other animal within %.0f m, and no pet out", kDogRange);
    overlay_toast("Watch: no dog nearby");
}

// WatchAuto: start when the nearest game dog (or whatever holds the player) is in a fight.
void auto_scan() {
    Entity t{};
    const char* src = "";
    Ped player = natives::player_ped();
    if (!natives::does_exist(player)) return;  // loading or respawning
    if (find_game_dog(player, true, t, &src)) begin(t, src, true);
}

}  // namespace

void watch_toggle() {
    if (g_on) {
        g_auto_after = GetTickCount64() + 30000;  // stopped by hand: WatchAuto waits before starting again
        return stop("key");
    }
    __try {
        start_watch();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("watch: start faulted");
        g_on = false;
    }
}

void watch_tick() {
    ULONGLONG now = GetTickCount64();
    if (!g_on) {
        if (!config_get().watch_auto || g_auto_off || now < g_auto_after || now - g_last_auto_scan < kAutoScanMs) return;
        g_last_auto_scan = now;
        __try {
            auto_scan();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            logf("watch: auto scan faulted - WatchAuto off for this session");
            g_auto_off = true;
            g_on = false;
        }
        return;
    }
    if (now - g_started > kMaxWatchMs) return stop("10 minute limit");
    if (now - g_last_sample < kSampleMs) return;
    g_last_sample = now;
    __try {
        sample(now);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("watch: sample faulted - stopping, WatchAuto off for this session");
        g_auto_off = true;
        g_on = false;
    }
}

}  // namespace cp
