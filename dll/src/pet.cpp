#include "cp_pet.h"
#include "cp_i18n.h"
#include "cp_log.h"
#include "cp_natives.h"
#include "cp_overlay.h"
#include "cp_spawn.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <windows.h>

namespace cp {
namespace {

PetState g_st;
Settings g_set;
bool g_dirty = false;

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

constexpr ULONGLONG kSpawnDebounceMs = 1000;

int g_fallback_idx = -1;  // -1 = primary breed, then 0..n fallbacks
bool g_want_human = false;
Vector3 g_spawn_pos{};
float g_spawn_heading = 0;
ULONGLONG g_last_spawn_req = 0;

// Orphaned test/pet peds from Enter spam before debounce (delete on next spawn).
constexpr int kOrphanCap = 8;
Ped g_orphans[kOrphanCap]{};
int g_orphan_n = 0;

void orphan_push(Ped p) {
    if (!p.valid()) return;
    if (g_orphan_n < kOrphanCap) {
        g_orphans[g_orphan_n++] = p;
        return;
    }
    // Cap full — try delete immediately.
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

bool spawn_debounce_ok(const char* who) {
    ULONGLONG now = GetTickCount64();
    if (g_last_spawn_req && now - g_last_spawn_req < kSpawnDebounceMs) {
        logf("%s ignored — debounce %llu ms left", who,
             (unsigned long long)(kSpawnDebounceMs - (now - g_last_spawn_req)));
        return false;
    }
    return true;
}

void mark_spawn_req() { g_last_spawn_req = GetTickCount64(); }

void dismiss_current_ped(const char* reason) {
    if (!g_st.ped.valid()) return;
    logf("pet dismiss current: %s a=%016llX b=%016llX", reason, (unsigned long long)g_st.ped.a,
         (unsigned long long)g_st.ped.b);
    natives::blip_remove(g_st.blip);
    Ped old = g_st.ped;
    __try {
        if (natives::does_exist(old)) natives::delete_entity(old);
        else
            orphan_push(old);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        orphan_push(old);
    }
    g_st.ped = {};
    g_st.in_vehicle = false;
}

bool alive() {
    return g_st.ped.valid() && natives::does_exist(g_st.ped) && !natives::is_dead(g_st.ped);
}

void apply_follow() {
    if (!alive()) return;
    auto player = natives::player_ped();
    natives::clear_tasks(g_st.ped, false);
    natives::task_follow(g_st.ped, player);
    natives::set_move_rate(g_st.ped, g_set.hunger < 30.f ? 0.85f : 1.05f);
    g_st.mode = Mode::Following;
    g_st.status = tr(g_set.lang_enum(), "status_following");
    g_st.last_follow = GetTickCount64();
}

void finish_spawn_ok(Ped ped) {
    g_st.ped = ped;
    natives::set_mission(ped);
    natives::set_blocking(ped, true);
    natives::set_rel_group(ped, natives::REL_COMPANION);
    natives::set_rel_between(1, natives::REL_COMPANION, natives::REL_PLAYER);
    natives::set_rel_between(1, natives::REL_PLAYER, natives::REL_COMPANION);
    if (g_set.invincible) natives::set_invincible(ped, true);
    if (g_set.blip) g_st.blip = natives::blip_add(ped);
    g_st.mode = Mode::Following;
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
}

bool queue_model(uint64_t key, const char* label, SpawnKind kind) {
    logf("pet spawn queue model=0x%016llX label=%s kind=%d", (unsigned long long)key, label, (int)kind);
    return spawn_request(key, g_spawn_pos, g_spawn_heading, kind, label);
}

bool try_next_fallback() {
    g_fallback_idx++;
    if (g_fallback_idx < 0) g_fallback_idx = 0;
    if (g_want_human) {
        // Human test: ambient_malebody already tried; try female ambient once.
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
        // Skip if same as primary breed already tried.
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

void pet_init(PetState& st, Settings& s) {
    g_set = s;
    g_st = st;
    auto& list = g_set.species_enum() == Species::Dog ? breeds_dogs() : breeds_cats();
    for (size_t i = 0; i < list.size(); i++)
        if (list[i].id == g_set.breed_id) g_st.breed_idx = i;
    size_t n = 0;
    auto names = name_presets(g_set.lang_enum(), &n);
    for (size_t i = 0; i < n; i++)
        if (names[i] == g_set.name) g_st.name_idx = i;
}

const Breed& pet_breed(const PetState& st, const Settings& s) {
    auto& list = s.species_enum() == Species::Dog ? breeds_dogs() : breeds_cats();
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
    auto& list = s.species_enum() == Species::Dog ? breeds_dogs() : breeds_cats();
    int n = (int)list.size();
    int i = (int)st.breed_idx + dir;
    if (i < 0) i = n - 1;
    if (i >= n) i = 0;
    st.breed_idx = (size_t)i;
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
    s.set_species(s.species_enum() == Species::Dog ? Species::Cat : Species::Dog);
    st.breed_idx = 0;
}

void pet_summon_or_dismiss() {
    if (spawn_busy() || g_st.mode == Mode::Spawning) {
        logf("key F8 ignored — spawn busy/spawning");
        return;
    }
    if (alive()) {
        if (!spawn_debounce_ok("key F8 dismiss")) return;
        mark_spawn_req();
        dismiss_current_ped("F8 dismiss");
        orphan_cleanup();
        g_st.mode = Mode::Dismissed;
        char buf[128];
        snprintf(buf, sizeof(buf), g_set.lang_enum() == Lang::Tr ? "%s gönderildi" : "%s dismissed",
                 pet_name(g_st, g_set));
        g_st.status = buf;
        overlay_toast(buf);
        return;
    }
    if (!spawn_debounce_ok("key F8 summon")) return;
    auto player = natives::player_ped();
    if (!player.valid()) {
        logf("summon: player ped invalid");
        g_st.status = tr(g_set.lang_enum(), "status_spawn_fail");
        return;
    }
    orphan_cleanup();
    g_spawn_pos = natives::offset_from(player, Vector3::make(0, 2, 0));
    g_spawn_heading = natives::heading(player);
    g_want_human = false;
    g_fallback_idx = -1;
    auto breed = pet_breed(g_st, g_set);
    logf("F8 summon: breed=%s model=0x%016llX", breed.id, (unsigned long long)breed.hash64);
    if (!queue_model(breed.hash64, breed.id, SpawnKind::Pet)) {
        g_st.status = tr(g_set.lang_enum(), "status_spawn_fail");
        overlay_toast(g_st.status.c_str());
        return;
    }
    mark_spawn_req();
    g_st.mode = Mode::Spawning;
    g_st.status = tr(g_set.lang_enum(), "status_spawning");
}

void pet_test_spawn_human() {
    if (spawn_busy() || g_st.mode == Mode::Spawning) {
        logf("test human spawn ignored — busy");
        return;
    }
    if (!spawn_debounce_ok("test human")) return;
    // Always clear previous pet/test ped + any orphans before a new test spawn.
    if (g_st.ped.valid()) {
        if (alive())
            dismiss_current_ped("test human replace");
        else {
            orphan_push(g_st.ped);
            g_st.ped = {};
            natives::blip_remove(g_st.blip);
        }
    }
    orphan_cleanup();
    auto player = natives::player_ped();
    if (!player.valid()) return;
    g_spawn_pos = natives::offset_from(player, Vector3::make(0, 2.5f, 0));
    g_spawn_heading = natives::heading(player);
    g_want_human = true;
    g_fallback_idx = -1;
    // ambient_malebody — normal ambient ped (player_story needs outfit streaming).
    if (!queue_model(natives::MODEL_AMBIENT_MALEBODY, "ambient_malebody", SpawnKind::HumanTest)) {
        overlay_toast(tr(g_set.lang_enum(), "status_spawn_fail"));
        return;
    }
    mark_spawn_req();
    g_st.mode = Mode::Spawning;
    g_st.status = tr(g_set.lang_enum(), "status_spawning");
    overlay_toast(g_set.lang_enum() == Lang::Tr ? "Test: ambient insan pedi çağrılıyor"
                                                : "Test: spawning ambient human ped");
}

void pet_cmd_follow() {
    if (!alive()) return;
    if (g_set.hunger < 25.f || g_set.affection < 25.f)
        g_st.status = tr(g_set.lang_enum(), "status_obey_slow");
    apply_follow();
}
void pet_cmd_sit() {
    if (!alive()) return;
    natives::clear_tasks(g_st.ped, false);
    natives::task_stand(g_st.ped, 600000);
    g_st.mode = Mode::Staying;
    g_st.status = tr(g_set.lang_enum(), "status_staying");
}
void pet_cmd_come() {
    if (!alive()) return;
    natives::clear_tasks(g_st.ped, false);
    natives::task_go_to(g_st.ped, natives::player_ped());
    g_st.mode = Mode::Coming;
    g_st.status = tr(g_set.lang_enum(), "status_coming");
}
void pet_cmd_attack() {
    if (!alive() || !g_set.attack_enabled) return;
    int idx = natives::player_index();
    Entity t{};
    bool ok = false;
    if (natives::free_aiming(idx)) ok = natives::free_aim_target(idx, t);
    if (!ok) ok = natives::player_target(idx, t);
    if (!ok) {
        g_st.status = tr(g_set.lang_enum(), "status_no_target");
        overlay_toast(g_st.status.c_str());
        return;
    }
    if (g_set.never_attack_player && t == natives::player_ped()) {
        g_st.status = tr(g_set.lang_enum(), "status_no_target");
        return;
    }
    natives::clear_tasks(g_st.ped, false);
    natives::task_combat(g_st.ped, t, true);
    g_st.mode = Mode::Attacking;
    char buf[128];
    snprintf(buf, sizeof(buf), g_set.lang_enum() == Lang::Tr ? "%s hedefe gidiyor" : "%s engaging target",
             pet_name(g_st, g_set));
    g_st.status = buf;
    overlay_toast(buf);
}
void pet_cmd_stand_down() {
    if (!alive()) return;
    apply_follow();
    char buf[128];
    snprintf(buf, sizeof(buf), g_set.lang_enum() == Lang::Tr ? "%s geri çekildi" : "%s stood down",
             pet_name(g_st, g_set));
    g_st.status = buf;
    overlay_toast(buf);
}
void pet_cmd_feed() {
    auto now = GetTickCount64();
    if (now - g_st.last_feed < 8000) return;
    g_st.last_feed = now;
    g_set.hunger = (std::min)(100.f, g_set.hunger + 35.f);
    g_set.affection = (std::min)(100.f, g_set.affection + 5.f);
    g_st.status = tr(g_set.lang_enum(), "status_fed");
    overlay_toast(g_st.status.c_str());
    g_dirty = true;
}
void pet_cmd_pet() {
    if (!alive()) return;
    auto now = GetTickCount64();
    if (now - g_st.last_pet < 5000) return;
    auto a = natives::coords(natives::player_ped());
    auto b = natives::coords(g_st.ped);
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    if (std::sqrt(dx * dx + dy * dy + dz * dz) > 3.5f) return;
    g_st.last_pet = now;
    g_set.affection = (std::min)(100.f, g_set.affection + 20.f);
    g_st.status = tr(g_set.lang_enum(), "status_petted");
    overlay_toast(g_st.status.c_str());
    g_dirty = true;
}

void pet_tick() {
    // Spawn state machine MUST run on the elected script tick.
    if (g_st.mode == Mode::Spawning || spawn_busy()) {
        Ped out{};
        int r = spawn_tick(&out);
        if (r == 1) {
            finish_spawn_ok(out);
        } else if (r < 0) {
            if (try_next_fallback()) {
                // stay in Spawning (dog fallbacks or ambient_femalebody)
            } else {
                g_st.mode = Mode::Dismissed;
                g_st.status = tr(g_set.lang_enum(), "status_spawn_fail");
                overlay_toast(g_st.status.c_str());
                g_want_human = false;
                g_fallback_idx = -1;
            }
        }
        return;
    }

    if (g_st.ped.valid() && !alive()) {
        natives::blip_remove(g_st.blip);
        g_st.ped = {};
        g_st.mode = Mode::Dismissed;
        g_st.in_vehicle = false;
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

    if (g_set.vehicle_passenger && alive() && g_st.mode != Mode::Staying && g_st.mode != Mode::Attacking) {
        auto player = natives::player_ped();
        bool pin = natives::in_any_vehicle(player);
        bool vin = natives::in_any_vehicle(g_st.ped);
        if (pin && !vin && !g_st.in_vehicle) {
            auto veh = natives::vehicle_using(player);
            if (veh.valid()) {
                for (int seat : {0, 1, 2}) {
                    if (natives::seat_free(veh, seat)) {
                        natives::clear_tasks(g_st.ped, false);
                        natives::task_enter_veh(g_st.ped, veh, seat);
                        g_st.in_vehicle = true;
                        g_st.mode = Mode::Vehicle;
                        g_st.status = tr(g_set.lang_enum(), "status_vehicle");
                        break;
                    }
                }
            }
        } else if (!pin && (vin || g_st.in_vehicle)) {
            natives::task_leave_any(g_st.ped);
            g_st.in_vehicle = false;
            apply_follow();
        } else if (pin && vin) {
            g_st.mode = Mode::Vehicle;
            g_st.in_vehicle = true;
        }
    }

    if (g_st.mode == Mode::Following && alive() && !g_st.in_vehicle && now - g_st.last_follow > 8000)
        apply_follow();
}

}  // namespace cp
