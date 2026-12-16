#include "cp_watch.h"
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
constexpr int kTaskScanMax = 600;  // GET_IS_TASK_ACTIVE ids 0..599

bool g_on = false;
bool g_task_fault = false;  // GET_IS_TASK_ACTIVE faulted: stop scanning (each fault is logged by the invoker)
Entity g_ped{};
ULONGLONG g_started = 0, g_last_sample = 0, g_last_full = 0;
std::string g_last_line;
std::vector<int> g_tasks, g_victim_tasks;
Entity g_victim{};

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

void stop(const char* why) {
    if (!g_on) return;
    g_on = false;
    logf("watch: stopped (%s) after %.1f s", why, (GetTickCount64() - g_started) / 1000.0);
    overlay_toast("Watch: stopped");
}

void sample(ULONGLONG now) {
    Entity p = g_ped;
    if (!natives::does_exist(p)) return stop("ped gone");
    Vector3 pc = natives::coords(p);
    Ped player = natives::player_ped();
    auto u8 = [&](uint64_t id, Entity e) { return (int)(natives::call_entity_raw(id, e) & 0xff); };

    Entity melee = natives::get_melee_target_for_ped(p);
    Entity target = natives::get_current_target_for_ped(p);
    Entity victim = melee.valid() ? melee : target;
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

void start_watch() {
    {
        int idx = natives::player_index();
        Ped player = natives::player_ped();
        Entity t{};
        const char* src = "aimed";
        if (!(natives::free_aiming(idx) && natives::free_aim_target(idx, t) && natives::is_entity_a_ped(t)) &&
            !(natives::player_target(idx, t) && natives::is_entity_a_ped(t))) {
            t = {};
            if (pet_alive(pet_state())) {
                t = pet_state().ped;
                src = "our pet";
            } else if (natives::get_closest_ped(natives::coords(player), 25.f, t) && !same(t, player)) {
                src = "closest ped";
            } else {
                t = {};
            }
        }
        if (!t.valid()) {
            logf("watch: nothing to watch (aim at a ped, or summon the pet)");
            overlay_toast("Watch: aim at a dog first");
            return;
        }
        // A missing native reads as 0 and would look like real data: say which ones are there.
        const uint64_t ids[] = {natives::GET_IS_ANIMAL, natives::IS_PED_IN_MELEE_COMBAT, natives::GET_PED_IS_GRAPPLING,
                                natives::GET_PED_IS_BEING_GRAPPLED, natives::GET_PED_GRAPPLE_STATE,
                                natives::GET_PED_GRAPPLE_STYLE, natives::GET_PED_GRAPPLER, natives::GET_IS_TASK_ACTIVE};
        char have[64] = {};
        for (int i = 0; i < 8; ++i) have[i] = native_exists(ids[i]) ? '1' : '0';
        logf("watch: natives present (animal,melee,grappling,grappled,gstate,gstyle,grappler,task) = %s", have);
        g_task_fault = false;
        g_ped = t;
        g_on = true;
        g_started = GetTickCount64();
        g_last_sample = g_last_full = 0;
        g_last_line.clear();
        g_tasks.clear();
        g_victim_tasks.clear();
        g_victim = {};
        logf("watch: started on %s (%s) a=%016llX b=%016llX", describe(t).c_str(), src, (unsigned long long)t.a,
             (unsigned long long)t.b);
        overlay_toast("Watch: on (Num . to stop)");
    }
}

}  // namespace

void watch_toggle() {
    if (g_on) return stop("key");
    __try {
        start_watch();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("watch: start faulted");
        g_on = false;
    }
}

void watch_tick() {
    if (!g_on) return;
    ULONGLONG now = GetTickCount64();
    if (now - g_started > kMaxWatchMs) return stop("10 minute limit");
    if (now - g_last_sample < kSampleMs) return;
    g_last_sample = now;
    __try {
        sample(now);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("watch: sample faulted - stopping");
        g_on = false;
    }
}

}  // namespace cp
