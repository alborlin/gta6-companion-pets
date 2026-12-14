#include "cp_pet.h"
#include "cp_breeds.h"
#include "cp_config.h"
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
float g_teleport_distance = 50.f;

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
constexpr ULONGLONG kEnterTimeoutMs = 6000;
constexpr ULONGLONG kFarStuckMs = 4000;
constexpr float kEnterTaskMaxDist = 8.f;
constexpr int32_t kBoneSpine3 = 24818;  // chest-ish
constexpr int32_t kBoneRHand = 57005;

int g_fallback_idx = -1;
bool g_want_human = false;
Vector3 g_spawn_pos{};
float g_spawn_heading = 0;
ULONGLONG g_last_spawn_req = 0;
int32_t g_hold_dict = 0;
bool g_hold_dict_tried = false;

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

bool alive() {
    return g_st.ped.valid() && natives::does_exist(g_st.ped) && !natives::is_dead(g_st.ped);
}

void apply_follow() {
    if (!alive() || g_st.carried) return;
    auto player = natives::player_ped();
    natives::clear_tasks(g_st.ped, false);
    natives::task_follow(g_st.ped, player);
    natives::set_move_rate(g_st.ped, g_set.hunger < 30.f ? 0.85f : 1.05f);
    g_st.mode = Mode::Following;
    g_st.status = tr(g_set.lang_enum(), "status_following");
    g_st.last_follow = GetTickCount64();
    g_st.in_vehicle = false;
    g_st.veh = {};
    g_st.veh_seat = -1;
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

void dismiss_current_ped(const char* reason) {
    if (!g_st.ped.valid()) return;
    if (g_st.carried) drop_carry("dismiss");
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
    g_st.carried = false;
    g_st.veh = {};
    g_st.veh_seat = -1;
}

int find_free_seat(Vehicle veh) {
    // Prefer passenger seats 0,1,2 (driver is typically -1).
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

void warp_into_vehicle(Vehicle veh, int seat) {
    logf("veh WARP SET_PED_INTO_VEHICLE seat=%d veh a=%016llX b=%016llX", seat, (unsigned long long)veh.a,
         (unsigned long long)veh.b);
    __try {
        natives::clear_tasks(g_st.ped, true);
        natives::set_blocking(g_st.ped, true);
        natives::set_ped_into_vehicle(g_st.ped, veh, seat);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("veh WARP faulted");
        return;
    }
    g_st.in_vehicle = true;
    g_st.mode = Mode::Vehicle;
    g_st.veh = veh;
    g_st.veh_seat = seat;
    g_st.status = tr(g_set.lang_enum(), "status_vehicle");
    logf("veh warp done; in_vehicle=%d", (int)natives::in_any_vehicle(g_st.ped));
}

void try_enter_vehicle(Vehicle veh) {
    if (!alive() || !veh.valid()) {
        logf("veh enter abort: alive=%d veh.valid=%d", (int)alive(), (int)veh.valid());
        return;
    }
    if (g_st.carried) drop_carry("enter vehicle");

    int seat = find_free_seat(veh);
    logf("veh enter: free_seat=%d", seat);
    if (seat < 0) {
        logf("veh enter: no free seat");
        return;
    }

    float d = dist3(natives::coords(g_st.ped), natives::coords(veh));
    // Animals often cannot complete TASK_ENTER_VEHICLE — warp when far or always as fallback path.
    bool prefer_warp = d > kEnterTaskMaxDist || g_set.species_enum() != Species::Dog;
    // Actually both cats and dogs are animals — try task when close, warp otherwise / on timeout.
    prefer_warp = d > kEnterTaskMaxDist;

    if (prefer_warp) {
        logf("veh enter: dist=%.1f > %.1f — warp", d, kEnterTaskMaxDist);
        warp_into_vehicle(veh, seat);
        return;
    }

    logf("veh enter: TASK_ENTER_VEHICLE seat=%d dist=%.1f", seat, d);
    __try {
        natives::clear_tasks(g_st.ped, false);
        natives::set_blocking(g_st.ped, true);
        natives::task_enter_veh(g_st.ped, veh, seat);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("veh TASK_ENTER_VEHICLE faulted — warping");
        warp_into_vehicle(veh, seat);
        return;
    }
    g_st.mode = Mode::EnteringVehicle;
    g_st.veh = veh;
    g_st.veh_seat = seat;
    g_st.last_veh_try = GetTickCount64();
    g_st.in_vehicle = false;
    g_st.status = tr(g_set.lang_enum(), "status_entering_vehicle");
}

void leave_vehicle() {
    if (!alive()) return;
    Vehicle veh = g_st.veh.valid() ? g_st.veh : natives::vehicle_using(g_st.ped);
    logf("veh leave: TASK_LEAVE_ANY_VEHICLE (veh a=%016llX b=%016llX)", (unsigned long long)veh.a,
         (unsigned long long)veh.b);
    bool left = false;
    __try {
        if (veh.valid()) natives::task_leave_veh(g_st.ped, veh, 0);
        natives::task_leave_any(g_st.ped);
        left = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("veh leave task faulted");
    }
    // Warp beside player if still in vehicle after a moment is handled by tick; do immediate warp if needed.
    auto player = natives::player_ped();
    if (natives::in_any_vehicle(g_st.ped)) {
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
        left = true;
    }
    (void)left;
    g_st.in_vehicle = false;
    g_st.veh = {};
    g_st.veh_seat = -1;
    apply_follow();
}

void tick_vehicle() {
    if (!g_set.vehicle_passenger || !alive()) return;
    if (g_st.mode == Mode::Staying || g_st.mode == Mode::Attacking) return;
    if (g_st.mode == Mode::Carried) return;  // carry path drops then seats

    auto player = natives::player_ped();
    if (!player.valid()) return;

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

    if (g_st.mode == Mode::EnteringVehicle) {
        if (vin) {
            logf("veh enter success (vin=1) seat=%d", g_st.veh_seat);
            g_st.in_vehicle = true;
            g_st.mode = Mode::Vehicle;
            g_st.status = tr(g_set.lang_enum(), "status_vehicle");
            return;
        }
        if (!pin) {
            logf("veh enter cancelled — player left vehicle");
            g_st.mode = Mode::Following;
            g_st.veh = {};
            apply_follow();
            return;
        }
        if (now - g_st.last_veh_try > kEnterTimeoutMs) {
            logf("veh enter timeout — warping into seat=%d", g_st.veh_seat);
            Vehicle v = pveh.valid() ? pveh : g_st.veh;
            int seat = g_st.veh_seat >= 0 ? g_st.veh_seat : find_free_seat(v);
            if (seat >= 0 && v.valid()) warp_into_vehicle(v, seat);
            else {
                g_st.mode = Mode::Following;
                apply_follow();
            }
        }
        return;
    }

    if (pin && !vin) {
        if (!pveh.valid()) {
            logf("veh: player in vehicle but GET_VEHICLE_PED_IS_USING invalid");
            return;
        }
        if (now - g_st.last_veh_try < 1500 && g_st.mode != Mode::Vehicle) return;
        g_st.last_veh_try = now;
        logf("veh: player IN vehicle a=%016llX b=%016llX — seating pet", (unsigned long long)pveh.a,
             (unsigned long long)pveh.b);
        try_enter_vehicle(pveh);
        return;
    }

    if (!pin && (vin || g_st.in_vehicle || g_st.mode == Mode::Vehicle)) {
        logf("veh: player OUT — pet leaving (vin=%d in_vehicle=%d)", (int)vin, (int)g_st.in_vehicle);
        leave_vehicle();
        return;
    }

    if (pin && vin) {
        g_st.mode = Mode::Vehicle;
        g_st.in_vehicle = true;
        // Keep passive.
        natives::set_blocking(g_st.ped, true);
    }
}

void tick_teleport() {
    if (!alive() || g_st.carried || g_st.in_vehicle) return;
    if (g_st.mode == Mode::EnteringVehicle || g_st.mode == Mode::Vehicle || g_st.mode == Mode::Carried) return;
    if (g_st.mode == Mode::Spawning || g_st.mode == Mode::Dismissed) return;

    auto player = natives::player_ped();
    if (!player.valid()) return;
    if (natives::in_any_vehicle(player)) return;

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
    if (breed.size != PetSize::Small) {
        logf("pet carry: too big breed=%s", breed.id);
        g_st.status = tr(g_set.lang_enum(), "status_too_big");
        overlay_toast(g_st.status.c_str());
        return;
    }
    if (g_st.in_vehicle || g_st.mode == Mode::EnteringVehicle) {
        logf("pet carry: blocked — in vehicle");
        return;
    }

    auto player = natives::player_ped();
    int bone = natives::ped_bone_index(player, kBoneSpine3);
    if (bone <= 0) bone = natives::ped_bone_index(player, kBoneRHand);
    logf("pet carry: attach bone_index=%d (spine3/hand)", bone);

    __try {
        natives::clear_tasks(g_st.ped, true);
        natives::set_blocking(g_st.ped, true);
        natives::set_can_ragdoll(g_st.ped, false);
        natives::set_collision(g_st.ped, false, true);
        natives::attach_to_entity(g_st.ped, player, bone, Vector3::make(0.15f, 0.25f, 0.15f),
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
    g_st.ped = ped;
    g_st.carried = false;
    g_st.in_vehicle = false;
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

void pet_apply_config(const Config& cfg) {
    g_teleport_distance = cfg.teleport_distance;
    config_set_runtime(cfg);
    overlay_set_hud_enabled(cfg.show_hud);
    logf("pet config: TeleportDistance=%.1f ShowHud=%d", g_teleport_distance, (int)cfg.show_hud);
}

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
    Species sp = s.species_enum();
    if (!breed_next_available(sp, &st.breed_idx, dir == 0 ? 1 : dir)) return;
    auto& list = sp == Species::Dog ? breeds_dogs() : breeds_cats();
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
    breed_next_available(s.species_enum(), &st.breed_idx, 0);
    auto& list = s.species_enum() == Species::Dog ? breeds_dogs() : breeds_cats();
    s.breed_id = list[st.breed_idx].id;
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
    // Skip invalid breed if catalog entry was hidden.
    if (!breed_model_available(pet_breed(g_st, g_set))) {
        pet_cycle_breed(g_st, g_set, 1);
        g_dirty = true;
    }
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
    if (g_st.carried) drop_carry("follow cmd");
    if (g_set.hunger < 25.f || g_set.affection < 25.f)
        g_st.status = tr(g_set.lang_enum(), "status_obey_slow");
    apply_follow();
}
void pet_cmd_sit() {
    if (!alive() || g_st.carried || g_st.in_vehicle) return;
    natives::clear_tasks(g_st.ped, false);
    natives::task_stand(g_st.ped, 600000);
    g_st.mode = Mode::Staying;
    g_st.status = tr(g_set.lang_enum(), "status_staying");
}
void pet_cmd_come() {
    if (!alive() || g_st.carried || g_st.in_vehicle) return;
    natives::clear_tasks(g_st.ped, false);
    natives::task_go_to(g_st.ped, natives::player_ped());
    g_st.mode = Mode::Coming;
    g_st.status = tr(g_set.lang_enum(), "status_coming");
}
void pet_cmd_attack() {
    if (!alive() || !g_set.attack_enabled || g_st.carried || g_st.in_vehicle) return;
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
    if (g_st.carried) drop_carry("stand down");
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
    if (!alive() || g_st.carried) return;
    auto now = GetTickCount64();
    if (now - g_st.last_pet < 5000) return;
    auto a = natives::coords(natives::player_ped());
    auto b = natives::coords(g_st.ped);
    if (dist3(a, b) > 3.5f) return;
    g_st.last_pet = now;
    g_set.affection = (std::min)(100.f, g_set.affection + 20.f);
    g_st.status = tr(g_set.lang_enum(), "status_petted");
    overlay_toast(g_st.status.c_str());
    g_dirty = true;
}

void pet_cmd_carry() {
    if (!alive()) {
        logf("pet carry: no live pet");
        return;
    }
    if (g_st.carried || g_st.mode == Mode::Carried) {
        drop_carry("toggle");
        return;
    }
    // If player is about to/in vehicle, drop is handled by vehicle tick after attach skip.
    start_carry();
}

void pet_tick() {
    if (g_st.mode == Mode::Spawning || spawn_busy()) {
        Ped out{};
        int r = spawn_tick(&out);
        if (r == 1) {
            finish_spawn_ok(out);
        } else if (r < 0) {
            if (try_next_fallback()) {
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
        g_st.carried = false;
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

    // Auto-drop carry when player enters a vehicle, then seat the pet.
    if (g_st.carried && alive()) {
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

    tick_vehicle();
    tick_teleport();

    if (g_st.mode == Mode::Following && alive() && !g_st.in_vehicle && !g_st.carried &&
        now - g_st.last_follow > 8000)
        apply_follow();
}

}  // namespace cp
