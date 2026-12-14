// Ped spawn for Scarlett 1.0.2.1 (ViceHook SPAWNING.md + spawnlab):
// REQUEST_MODEL → wait HAS_MODEL_LOADED → VI_CREATE_PED_ASYNC → pin → poll status 5
// → keep pin → visibility/component fixups → wait IS_PED_READY_TO_RENDER → unpin.
// There is no true sync CREATE_PED on this build.

#include "cp_spawn.h"
#include "cp_invoker.h"
#include "cp_log.h"
#include "cp_natives.h"
#include "cp_patterns.h"

#include <intrin.h>
#include <windows.h>

#include <cstdio>
#include <cstring>

namespace cp {
namespace {

constexpr uint64_t kPedTask = 0x50C400F33D4A0D55ull;
constexpr int kModelWaitFrames = 600;   // ~10–20 s
constexpr int kTaskWaitFrames = 300;    // ~5–10 s
constexpr int kReadyWaitFrames = 120;   // ~2–4 s after status 5
constexpr int kLogEvery = 30;
constexpr int kDiagEvery = 15;

enum class Phase { Idle, CheckModel, WaitModel, Create, PollTask, WaitReady, Done, Failed };

struct Job {
    Phase phase = Phase::Idle;
    SpawnKind kind = SpawnKind::Pet;
    uint64_t model = 0;
    Vector3 pos{};
    float heading = 0;
    char label[64]{};
    uint64_t holder[4]{};
    int frames = 0;
    int model_frames = 0;
    int ready_frames = 0;
    uint32_t token = 0;
    uint64_t last_status_word = 0;
    Ped result{};
    bool fixups_applied = false;
    bool still_pinned = false;
};
Job g_job;

bool readable(uint64_t p, size_t n) {
    MEMORY_BASIC_INFORMATION mi;
    if (p < 0x10000 || p + n < p) return false;
    for (uint64_t q = p & ~0xFFFull; q < p + n; q += 0x1000)
        if (!VirtualQuery(reinterpret_cast<void*>(q), &mi, sizeof(mi)) || mi.State != MEM_COMMIT ||
            (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mi.Protect & 0xEE))
            return false;
    return true;
}

bool rd(uint64_t p, void* out, size_t n) {
    if (!readable(p, n)) return false;
    __try {
        memcpy(out, reinterpret_cast<void*>(p), n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uint32_t token_for(uint64_t typeHash) {
    uint64_t prog = script_program(), tab = 0;
    uint32_t count = 0;
    if (!prog || !rd(prog + 0x148, &tab, 8) || !rd(prog + 0x144, &count, 4)) {
        logf("spawn: token_for — no script_program (prog=%p)", (void*)prog);
        return 0;
    }
    static uint8_t buf[136 * 4096];
    for (uint32_t i = 0; i < count && i < 64; i++) {
        struct {
            uint64_t mod, x;
            uint32_t base, end;
        } e;
        uint64_t recs = 0;
        if (!rd(tab + i * 24ull, &e, 24) || !rd(e.mod + 0x30, &recs, 8)) continue;
        for (uint32_t first = e.base; first < e.end; first += 4096) {
            uint32_t n = e.end - first < 4096 ? e.end - first : 4096;
            if (!rd(recs + (first - e.base) * 136ull, buf, n * 136ull)) break;
            for (uint32_t k = 0; k < n; k++)
                if (*reinterpret_cast<uint64_t*>(buf + k * 136 + 0x10) == typeHash) return first + k;
        }
    }
    logf("spawn: token_for — type 0x%016llX not in program table", (unsigned long long)typeHash);
    return 0;
}

DWORD engine_call(EnginePattern p, void* a, void* b) {
    auto hit = pattern(p);
    if (!hit.at) return 1;
    __try {
        reinterpret_cast<void (*)(void*, void*)>(hit.at)(a, b);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}

// Resolve strong handle; try game TLS block, then VIctory-style gs:[0x58]+0x80 base.
uint64_t resolve_strong(uint32_t handle) {
    auto try_ctx = [&](uint8_t* blk) -> uint64_t {
        if (!blk) return 0;
        __try {
            auto ctx = *reinterpret_cast<uint8_t**>(blk + 0x1470);
            if (!ctx) return 0;
            uint64_t slots = *reinterpret_cast<uint64_t*>(ctx + 0x1610);
            uint32_t stride = *reinterpret_cast<uint32_t*>(ctx + 0x161C);
            uint64_t v = 0;
            if (!rd(slots + ((handle >> 4) & 0xFFFFFF) * static_cast<uint64_t>(stride), &v, 8)) return 0;
            return v & 0x00FFFFFFFFFFFFFFull;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return 0;
        }
    };
    if (uint64_t a = try_ctx(game_tls_block())) return a;
    __try {
        auto blk = *reinterpret_cast<uint8_t**>(__readgsqword(0x58) + 0x80);
        return try_ctx(blk);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void unpin_if_needed() {
    if (!g_job.still_pinned) return;
    engine_call(P_UNPIN, g_job.holder, nullptr);
    g_job.still_pinned = false;
    logf("spawn: unpin issued (handle=0x%08X)", (unsigned)g_job.holder[0]);
}

void fail_job(const char* why) {
    logf("spawn FAIL: %s (model=0x%016llX label=%s frames=%d ready_frames=%d)", why,
         (unsigned long long)g_job.model, g_job.label, g_job.frames, g_job.ready_frames);
    if (g_job.model) {
        __try {
            natives::set_model_no_longer_needed(g_job.model);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    // Prefer leaving the pin if we never saw a stable ped; if we already have a ped
    // ref, unpin so the slot can recycle.
    if (g_job.result.valid()) unpin_if_needed();
    g_job.phase = Phase::Failed;
}

void log_ped_diag(const char* tag, Ped ped) {
    bool vis = false, vis_script = false, on_screen = false, ready = false, exists = false;
    int32_t alpha = -1;
    uint64_t model = 0;
    Vector3 c{};
    uint32_t stream_reqs = 0;
    __try {
        exists = ped.valid() && natives::does_exist(ped);
        if (exists) {
            vis = natives::is_entity_visible(ped);
            vis_script = natives::is_entity_visible_to_script(ped);
            on_screen = natives::is_entity_on_screen(ped);
            ready = natives::is_ped_ready_to_render(ped);
            alpha = natives::get_entity_alpha(ped);
            model = natives::get_entity_model(ped);
            c = natives::coords(ped);
            stream_reqs = natives::get_number_of_streaming_requests();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("spawn diag %s: FAULTED reading ped state", tag);
        return;
    }
    logf("spawn diag %s: EXIST=%d READY=%d VIS=%d VIS_SCRIPT=%d ON_SCREEN=%d ALPHA=%d "
         "MODEL=0x%016llX COORDS=(%.2f,%.2f,%.2f) STREAM_REQS=%u",
         tag, (int)exists, (int)ready, (int)vis, (int)vis_script, (int)on_screen, (int)alpha,
         (unsigned long long)model, c.x, c.y, c.z, stream_reqs);
}

void apply_visibility_fixups(Ped ped) {
    DWORD fault = 0;
    __try {
        natives::set_entity_visible(ped, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = GetExceptionCode();
    }
    logf("spawn fixup: SET_ENTITY_VISIBLE(true) fault=0x%08X", fault);

    fault = 0;
    __try {
        natives::reset_entity_alpha(ped);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = GetExceptionCode();
    }
    logf("spawn fixup: RESET_ENTITY_ALPHA fault=0x%08X", fault);

    fault = 0;
    __try {
        natives::set_entity_alpha(ped, 255, false);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = GetExceptionCode();
    }
    logf("spawn fixup: SET_ENTITY_ALPHA(255) fault=0x%08X", fault);

    fault = 0;
    bool ok = false;
    __try {
        ok = natives::try_set_ped_default_component_variation(ped);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = GetExceptionCode();
        ok = false;
    }
    logf("spawn fixup: SET_PED_DEFAULT_COMPONENT_VARIATION ok=%d fault=0x%08X (candidate)", (int)ok,
         fault);

    fault = 0;
    ok = false;
    __try {
        ok = natives::try_set_ped_random_component_variation(ped, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = GetExceptionCode();
        ok = false;
    }
    logf("spawn fixup: SET_PED_RANDOM_COMPONENT_VARIATION(0) ok=%d fault=0x%08X (candidate)", (int)ok,
         fault);

    fault = 0;
    __try {
        natives::request_collision_at_coord(g_job.pos);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = GetExceptionCode();
    }
    logf("spawn fixup: REQUEST_COLLISION_AT_COORD fault=0x%08X", fault);
}

bool start_create() {
    if (!patterns_spawn_ready()) {
        fail_job("pin/unpin patterns missing");
        return false;
    }
    g_job.token = token_for(kPedTask);
    if (!g_job.token) {
        fail_job("no ped task token in elected script program");
        return false;
    }
    logf("spawn create: token=%u model=0x%016llX pos=(%.2f,%.2f,%.2f) heading=%.2f", g_job.token,
         (unsigned long long)g_job.model, g_job.pos.x, g_job.pos.y, g_job.pos.z, g_job.heading);

    uint64_t cells[14] = {g_job.model, 0, 0, 0, 1, 0, 1, 0, 0, static_cast<uint32_t>(-15793149), 1, 0, 0,
                          g_job.token};
    memcpy(&cells[1], &g_job.pos, 16);
    memcpy(&cells[3], &g_job.heading, 4);
    for (int i = 0; i < 14; i++) logf("  cell[%d]=0x%016llX", i, (unsigned long long)cells[i]);

    native_init(natives::VI_CREATE_PED_ASYNC);
    for (uint64_t c : cells) native_push64(c);
    uint64_t task = native_call()[0];
    logf("spawn create: VI_CREATE_PED_ASYNC returned task=0x%llX", (unsigned long long)task);

    memset(g_job.holder, 0, sizeof(g_job.holder));
    if (!readable(task, 0x40)) {
        fail_job("task pointer not readable");
        return false;
    }
    uint64_t q0[8]{};
    rd(task, q0, 64);
    logf("spawn create: task@call %016llX %016llX %016llX %016llX | %016llX %016llX %016llX %016llX", q0[0],
         q0[1], q0[2], q0[3], q0[4], q0[5], q0[6], q0[7]);

    DWORD pin = engine_call(P_PIN, g_job.holder, reinterpret_cast<void*>(task));
    logf("spawn create: pin fault=0x%08X handle=0x%08X", pin, (unsigned)g_job.holder[0]);
    if (pin || !static_cast<uint32_t>(g_job.holder[0])) {
        fail_job("pin failed");
        return false;
    }
    g_job.still_pinned = true;
    g_job.phase = Phase::PollTask;
    g_job.frames = 0;
    g_job.last_status_word = 0;
    return true;
}

int finish_ready(Ped* out) {
    unpin_if_needed();
    log_ped_diag("final", g_job.result);
    if (g_job.model) natives::set_model_no_longer_needed(g_job.model);
    g_job.phase = Phase::Done;
    if (out) *out = g_job.result;
    logf("spawn OK: %s (ready_frames=%d)", g_job.label, g_job.ready_frames);
    return 1;
}

int poll_ready(Ped* out) {
    g_job.ready_frames++;
    Ped ped = g_job.result;

    if (!g_job.fixups_applied) {
        apply_visibility_fixups(ped);
        g_job.fixups_applied = true;
        log_ped_diag("post_fixup", ped);
    }

    bool ready = false;
    bool exists = false;
    __try {
        exists = ped.valid() && natives::does_exist(ped);
        if (exists) ready = natives::is_ped_ready_to_render(ped);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail_job("WaitReady probe faulted");
        return -1;
    }
    if (!exists) {
        fail_job("entity vanished during WaitReady");
        return -1;
    }

    if (g_job.ready_frames == 1 || g_job.ready_frames % kDiagEvery == 0 || ready)
        log_ped_diag(ready ? "ready" : "waiting", ped);

    // Re-assert visibility periodically while waiting for drawable stream.
    if (!ready && g_job.ready_frames % 30 == 0) {
        __try {
            natives::set_entity_visible(ped, true);
            natives::set_entity_alpha(ped, 255, false);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }

    if (ready) {
        logf("spawn ready: IS_PED_READY_TO_RENDER=1 at ready_frame=%d (kept pin until ready)",
             g_job.ready_frames);
        return finish_ready(out);
    }
    if (g_job.ready_frames >= kReadyWaitFrames) {
        logf("spawn ready: timeout after %d frames — finishing anyway (drawable may still stream)",
             g_job.ready_frames);
        return finish_ready(out);
    }
    return 0;
}

int poll_task(Ped* out) {
    g_job.frames++;
    uint32_t handle = static_cast<uint32_t>(g_job.holder[0]);
    uint64_t at = resolve_strong(handle);
    if (!at) {
        if (g_job.frames % kLogEvery == 1)
            logf("spawn poll: frame=%d handle=0x%08X resolve_strong=0 (waiting)", g_job.frames, handle);
        if (g_job.frames >= kTaskWaitFrames) {
            fail_job("timeout waiting for strong handle resolve");
            return -1;
        }
        return 0;
    }
    uint64_t q[8] = {};
    if (!rd(at, q, sizeof(q))) {
        if (g_job.frames % kLogEvery == 1)
            logf("spawn poll: frame=%d task=0x%llX not readable", g_job.frames, (unsigned long long)at);
        if (g_job.frames >= kTaskWaitFrames) {
            fail_job("timeout: task not readable");
            return -1;
        }
        return 0;
    }
    uint8_t status = static_cast<uint8_t>((q[2] >> 16) & 0xFF);
    if (q[2] != g_job.last_status_word || g_job.frames % kLogEvery == 1) {
        logf("spawn poll: frame=%d task=0x%llX status=%u word2=0x%016llX ent=%016llX %016llX refuse=%016llX",
             g_job.frames, (unsigned long long)at, status, (unsigned long long)q[2],
             (unsigned long long)q[5], (unsigned long long)q[6], (unsigned long long)q[4]);
        g_job.last_status_word = q[2];
    }
    if (status == 5) {
        // Status 5 = entity created, but drawable/outfit may still be streaming.
        // Keep the task pinned and enter WaitReady instead of unpinning immediately.
        logf("spawn poll: status=5 at frame=%d — keeping pin, entering WaitReady", g_job.frames);
        if (q[4]) {
            fail_job("task refused (q[4] non-zero)");
            return -1;
        }
        Ped ped{};
        memcpy(&ped, &q[5], sizeof(Entity));
        bool exists = false;
        __try {
            exists = ped.valid() && natives::does_exist(ped);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            exists = false;
        }
        logf("spawn poll: ped a=%016llX b=%016llX DOES_ENTITY_EXIST=%d (pre-ready)",
             (unsigned long long)ped.a, (unsigned long long)ped.b, (int)exists);
        if (!exists) {
            fail_job("entity missing after status 5");
            return -1;
        }
        g_job.result = ped;
        g_job.ready_frames = 0;
        g_job.fixups_applied = false;
        g_job.phase = Phase::WaitReady;
        log_ped_diag("status5", ped);
        return 0;
    }
    if (g_job.frames >= kTaskWaitFrames) {
        fail_job("timeout waiting for task status 5");
        return -1;
    }
    return 0;
}

}  // namespace

bool spawn_busy() {
    return g_job.phase != Phase::Idle && g_job.phase != Phase::Done && g_job.phase != Phase::Failed;
}

void spawn_cancel() {
    // Always fully reset the async-task slot (pin/holder/phase) so a later summon never
    // reuses a live CREATE_PED task pointer.
    const auto was = g_job.phase;
    if (was != Phase::Idle) logf("spawn cancel (was phase=%d)", (int)was);
    if (g_job.still_pinned) unpin_if_needed();
    memset(g_job.holder, 0, sizeof(g_job.holder));
    g_job.still_pinned = false;
    g_job.result = {};
    g_job.last_status_word = 0;
    g_job.token = 0;
    g_job.frames = 0;
    g_job.ready_frames = 0;
    g_job.model_frames = 0;
    g_job.fixups_applied = false;
    g_job.phase = Phase::Idle;
    g_job = {};
}

bool spawn_request(uint64_t model_key, Vector3 pos, float heading, SpawnKind kind, const char* label) {
    if (spawn_busy()) {
        logf("spawn_request ignored — already busy (phase=%d)", (int)g_job.phase);
        return false;
    }
    // Hard-reset any leftover pin/task before starting a new create.
    spawn_cancel();
    g_job = {};
    g_job.model = model_key;
    g_job.pos = pos;
    g_job.heading = heading;
    g_job.kind = kind;
    g_job.phase = Phase::CheckModel;
    snprintf(g_job.label, sizeof(g_job.label), "%s", label && *label ? label : "model");
    logf("spawn_request queued: kind=%s label=%s model=0x%016llX pos=(%.2f,%.2f,%.2f) heading=%.2f",
         kind == SpawnKind::HumanTest ? "human_test" : "pet", g_job.label, (unsigned long long)model_key, pos.x,
         pos.y, pos.z, heading);
    return true;
}

int spawn_tick(Ped* out) {
    if (g_job.phase == Phase::Idle) return 0;
    if (g_job.phase == Phase::Done) {
        if (out) *out = g_job.result;
        g_job.phase = Phase::Idle;
        return 1;
    }
    if (g_job.phase == Phase::Failed) {
        g_job.phase = Phase::Idle;
        return -1;
    }

    if (g_job.phase == Phase::CheckModel) {
        bool valid = false, in_cd = false, loaded = false;
        __try {
            valid = natives::is_model_valid(g_job.model);
            in_cd = natives::is_model_in_cdimage(g_job.model);
            loaded = natives::has_model_loaded(g_job.model);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fail_job("model probe faulted");
            return -1;
        }
        logf("spawn model: IS_MODEL_VALID=%d IS_MODEL_IN_CDIMAGE=%d HAS_MODEL_LOADED=%d key=0x%016llX (%s)",
             (int)valid, (int)in_cd, (int)loaded, (unsigned long long)g_job.model, g_job.label);
        if (!valid && !in_cd) {
            fail_job("model not valid / not in cdimage");
            return -1;
        }
        if (loaded) {
            g_job.phase = Phase::Create;
        } else {
            __try {
                natives::request_model(g_job.model);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                fail_job("REQUEST_MODEL faulted");
                return -1;
            }
            logf("spawn model: REQUEST_MODEL issued");
            g_job.phase = Phase::WaitModel;
            g_job.model_frames = 0;
        }
        return 0;
    }

    if (g_job.phase == Phase::WaitModel) {
        g_job.model_frames++;
        bool loaded = false;
        __try {
            loaded = natives::has_model_loaded(g_job.model);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fail_job("HAS_MODEL_LOADED faulted");
            return -1;
        }
        if (loaded) {
            logf("spawn model: HAS_MODEL_LOADED=1 after %d frames", g_job.model_frames);
            g_job.phase = Phase::Create;
            return 0;
        }
        if (g_job.model_frames % kLogEvery == 1)
            logf("spawn model: waiting HAS_MODEL_LOADED frame=%d", g_job.model_frames);
        // Re-request periodically (streaming can drop the request).
        if (g_job.model_frames % 60 == 0) {
            __try {
                natives::request_model(g_job.model);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
        if (g_job.model_frames >= kModelWaitFrames) {
            fail_job("timeout waiting HAS_MODEL_LOADED");
            return -1;
        }
        return 0;
    }

    if (g_job.phase == Phase::Create) {
        if (!start_create()) return -1;
        return 0;
    }

    if (g_job.phase == Phase::PollTask) return poll_task(out);
    if (g_job.phase == Phase::WaitReady) return poll_ready(out);

    return 0;
}

// --- Object spawn (CREATE_OBJECT_NO_OFFSET / VI_CREATE_OBJECT_ASYNC) ---

constexpr int kObjModelWaitFrames = 300;
constexpr int kObjTaskWaitFrames = 240;

enum class ObjPhase { Idle, CheckModel, WaitModel, Create, PollTask, Done, Failed };

struct ObjJob {
    ObjPhase phase = ObjPhase::Idle;
    uint64_t model = 0;
    Vector3 pos{};
    char label[64]{};
    uint64_t holder[4]{};
    int frames = 0;
    int model_frames = 0;
    uint32_t token = 0;
    uint64_t type_hash = 0;
    uint64_t last_status_word = 0;
    Entity result{};
    bool still_pinned = false;
    int try_type_idx = 0;
};
ObjJob g_obj;

uint32_t g_cached_obj_token = 0;
uint64_t g_cached_obj_type = 0;
bool g_obj_types_logged = false;

void collect_script_type_hashes(uint64_t* out, int* count, int cap) {
    *count = 0;
    uint64_t prog = script_program(), tab = 0;
    uint32_t nmod = 0;
    if (!prog || !rd(prog + 0x148, &tab, 8) || !rd(prog + 0x144, &nmod, 4)) return;
    static uint8_t buf[136 * 4096];
    for (uint32_t i = 0; i < nmod && i < 64; i++) {
        struct {
            uint64_t mod, x;
            uint32_t base, end;
        } e;
        uint64_t recs = 0;
        if (!rd(tab + i * 24ull, &e, 24) || !rd(e.mod + 0x30, &recs, 8)) continue;
        for (uint32_t first = e.base; first < e.end; first += 4096) {
            uint32_t n = e.end - first < 4096 ? e.end - first : 4096;
            if (!rd(recs + (first - e.base) * 136ull, buf, n * 136ull)) break;
            for (uint32_t k = 0; k < n; k++) {
                uint64_t th = *reinterpret_cast<uint64_t*>(buf + k * 136 + 0x10);
                if (!th) continue;
                bool seen = false;
                for (int j = 0; j < *count; j++)
                    if (out[j] == th) {
                        seen = true;
                        break;
                    }
                if (seen) continue;
                if (*count < cap) out[(*count)++] = th;
            }
        }
    }
}

void obj_unpin() {
    if (!g_obj.still_pinned) return;
    engine_call(P_UNPIN, g_obj.holder, nullptr);
    g_obj.still_pinned = false;
    logf("object spawn: unpin handle=0x%08X", (unsigned)g_obj.holder[0]);
}

void obj_fail(const char* why) {
    logf("object spawn FAIL: %s (model=0x%016llX label=%s frames=%d)", why, (unsigned long long)g_obj.model,
         g_obj.label, g_obj.frames);
    if (g_obj.model) {
        __try {
            natives::set_model_no_longer_needed(g_obj.model);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    if (g_obj.result.valid()) obj_unpin();
    else if (g_obj.still_pinned) obj_unpin();
    g_obj.phase = ObjPhase::Failed;
}

bool obj_try_create_with_token(uint32_t token, uint64_t type_hash) {
    // CREATE_OBJECT_NO_OFFSET: (model, Vector3, isNetwork, scriptHost, unused, dynamic, bool, int, cell, token)
    uint64_t cells[11] = {};
    cells[0] = g_obj.model;
    memcpy(&cells[1], &g_obj.pos, 16);
    cells[3] = 0;  // isNetwork
    cells[4] = 1;  // scriptHost
    cells[5] = 0;  // unused
    cells[6] = 1;  // dynamic
    cells[7] = 0;  // bool
    cells[8] = 0;  // int
    cells[9] = 0;  // cell
    cells[10] = token;
    logf("object spawn create: type=0x%016llX token=%u model=0x%016llX", (unsigned long long)type_hash, token,
         (unsigned long long)g_obj.model);

    native_init(natives::VI_CREATE_OBJECT_ASYNC);
    for (uint64_t c : cells) native_push64(c);
    uint64_t task = native_call()[0];
    logf("object spawn create: task=0x%llX", (unsigned long long)task);
    if (!task || !readable(task, 0x40)) return false;

    memset(g_obj.holder, 0, sizeof(g_obj.holder));
    DWORD pin = engine_call(P_PIN, g_obj.holder, reinterpret_cast<void*>(task));
    logf("object spawn create: pin fault=0x%08X handle=0x%08X", pin, (unsigned)g_obj.holder[0]);
    if (pin || !static_cast<uint32_t>(g_obj.holder[0])) return false;
    g_obj.still_pinned = true;
    g_obj.token = token;
    g_obj.type_hash = type_hash;
    g_obj.frames = 0;
    g_obj.last_status_word = 0;
    g_obj.phase = ObjPhase::PollTask;
    return true;
}

bool obj_start_create() {
    if (!patterns_spawn_ready()) {
        obj_fail("pin/unpin patterns missing");
        return false;
    }

    // Prefer cached working object task type/token.
    if (g_cached_obj_token) {
        if (obj_try_create_with_token(g_cached_obj_token, g_cached_obj_type)) return true;
        logf("object spawn: cached token failed — rediscovering");
        g_cached_obj_token = 0;
        g_cached_obj_type = 0;
    }

    uint64_t types[64]{};
    int ntypes = 0;
    collect_script_type_hashes(types, &ntypes, 64);
    if (!g_obj_types_logged) {
        g_obj_types_logged = true;
        logf("object spawn: script type hashes n=%d", ntypes);
        for (int i = 0; i < ntypes; i++)
            logf("  type[%d]=0x%016llX", i, (unsigned long long)types[i]);
    }

    // Try token 0, then ped task type, then every discovered type.
    if (obj_try_create_with_token(0, 0)) return true;

    uint32_t ped_tok = token_for(kPedTask);
    if (ped_tok && obj_try_create_with_token(ped_tok, kPedTask)) return true;

    for (int i = g_obj.try_type_idx; i < ntypes; i++) {
        uint32_t tok = token_for(types[i]);
        if (!tok) continue;
        g_obj.try_type_idx = i + 1;
        if (obj_try_create_with_token(tok, types[i])) return true;
        // pin failed — try next type next frame
        if (g_obj.still_pinned) obj_unpin();
        memset(g_obj.holder, 0, sizeof(g_obj.holder));
    }

    obj_fail("no working object create token");
    return false;
}

int obj_poll_task(Entity* out) {
    g_obj.frames++;
    uint32_t handle = static_cast<uint32_t>(g_obj.holder[0]);
    uint64_t at = resolve_strong(handle);
    if (!at) {
        if (g_obj.frames % kLogEvery == 1)
            logf("object spawn poll: frame=%d handle=0x%08X resolve=0", g_obj.frames, handle);
        if (g_obj.frames >= kObjTaskWaitFrames) {
            // This token didn't produce an entity — try next type.
            obj_unpin();
            memset(g_obj.holder, 0, sizeof(g_obj.holder));
            g_obj.phase = ObjPhase::Create;
            g_obj.frames = 0;
            logf("object spawn: token timeout — trying next type idx=%d", g_obj.try_type_idx);
            return 0;
        }
        return 0;
    }
    uint64_t q[8] = {};
    if (!rd(at, q, sizeof(q))) {
        if (g_obj.frames >= kObjTaskWaitFrames) {
            obj_fail("timeout: task not readable");
            return -1;
        }
        return 0;
    }
    uint8_t status = static_cast<uint8_t>((q[2] >> 16) & 0xFF);
    if (q[2] != g_obj.last_status_word || g_obj.frames % kLogEvery == 1) {
        logf("object spawn poll: frame=%d status=%u word2=0x%016llX ent=%016llX %016llX", g_obj.frames, status,
             (unsigned long long)q[2], (unsigned long long)q[5], (unsigned long long)q[6]);
        g_obj.last_status_word = q[2];
    }
    if (status == 5) {
        if (q[4]) {
            obj_fail("task refused");
            return -1;
        }
        Entity ent{};
        memcpy(&ent, &q[5], sizeof(Entity));
        bool exists = false;
        __try {
            exists = ent.valid() && natives::does_exist(ent);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            exists = false;
        }
        logi("object spawn poll: status=5 EXISTS=%d a=%016llX b=%016llX", (int)exists, (unsigned long long)ent.a,
             (unsigned long long)ent.b);
        if (!exists) {
            obj_fail("entity missing after status 5");
            return -1;
        }
        g_obj.result = ent;
        g_cached_obj_token = g_obj.token;
        g_cached_obj_type = g_obj.type_hash;
        logf("object spawn: cached type=0x%016llX token=%u", (unsigned long long)g_cached_obj_type,
             g_cached_obj_token);
        obj_unpin();
        if (g_obj.model) natives::set_model_no_longer_needed(g_obj.model);
        g_obj.phase = ObjPhase::Done;
        if (out) *out = g_obj.result;
        logi("object spawn OK: %s a=%016llX b=%016llX", g_obj.label, (unsigned long long)ent.a,
             (unsigned long long)ent.b);
        return 1;
    }
    if (g_obj.frames >= kObjTaskWaitFrames) {
        obj_unpin();
        memset(g_obj.holder, 0, sizeof(g_obj.holder));
        g_obj.phase = ObjPhase::Create;
        g_obj.frames = 0;
        logf("object spawn: status timeout — next type idx=%d", g_obj.try_type_idx);
        return 0;
    }
    return 0;
}

bool object_spawn_busy() {
    return g_obj.phase != ObjPhase::Idle && g_obj.phase != ObjPhase::Done && g_obj.phase != ObjPhase::Failed;
}

void object_spawn_cancel() {
    if (g_obj.phase == ObjPhase::Idle) return;
    logf("object spawn cancel (phase=%d)", (int)g_obj.phase);
    if (g_obj.still_pinned) obj_unpin();
    g_obj = {};
}

bool object_spawn_request(uint64_t model_key, Vector3 pos, const char* label) {
    if (object_spawn_busy()) {
        logf("object_spawn_request ignored — busy");
        return false;
    }
    if (spawn_busy()) {
        logf("object_spawn_request ignored — ped spawn busy");
        return false;
    }
    g_obj = {};
    g_obj.model = model_key;
    g_obj.pos = pos;
    g_obj.phase = ObjPhase::CheckModel;
    snprintf(g_obj.label, sizeof(g_obj.label), "%s", label && *label ? label : "object");
    logf("object_spawn_request: label=%s model=0x%016llX pos=(%.2f,%.2f,%.2f)", g_obj.label,
         (unsigned long long)model_key, pos.x, pos.y, pos.z);
    return true;
}

int object_spawn_tick(Entity* out) {
    if (g_obj.phase == ObjPhase::Idle) return 0;
    if (g_obj.phase == ObjPhase::Done) {
        if (out) *out = g_obj.result;
        g_obj.phase = ObjPhase::Idle;
        return 1;
    }
    if (g_obj.phase == ObjPhase::Failed) {
        g_obj.phase = ObjPhase::Idle;
        return -1;
    }

    if (g_obj.phase == ObjPhase::CheckModel) {
        bool valid = false, in_cd = false, loaded = false;
        __try {
            valid = natives::is_model_valid(g_obj.model);
            in_cd = natives::is_model_in_cdimage(g_obj.model);
            loaded = natives::has_model_loaded(g_obj.model);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            obj_fail("model probe faulted");
            return -1;
        }
        logf("object spawn model: VALID=%d CDIMAGE=%d LOADED=%d key=0x%016llX (%s)", (int)valid, (int)in_cd,
             (int)loaded, (unsigned long long)g_obj.model, g_obj.label);
        if (!valid && !in_cd) {
            obj_fail("model not valid / not in cdimage");
            return -1;
        }
        if (loaded) {
            g_obj.phase = ObjPhase::Create;
        } else {
            __try {
                natives::request_model(g_obj.model);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                obj_fail("REQUEST_MODEL faulted");
                return -1;
            }
            g_obj.phase = ObjPhase::WaitModel;
            g_obj.model_frames = 0;
        }
        return 0;
    }

    if (g_obj.phase == ObjPhase::WaitModel) {
        g_obj.model_frames++;
        bool loaded = false;
        __try {
            loaded = natives::has_model_loaded(g_obj.model);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            obj_fail("HAS_MODEL_LOADED faulted");
            return -1;
        }
        if (loaded) {
            g_obj.phase = ObjPhase::Create;
            return 0;
        }
        if (g_obj.model_frames % 60 == 0) {
            __try {
                natives::request_model(g_obj.model);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
        if (g_obj.model_frames >= kObjModelWaitFrames) {
            obj_fail("timeout waiting HAS_MODEL_LOADED");
            return -1;
        }
        return 0;
    }

    if (g_obj.phase == ObjPhase::Create) {
        if (!obj_start_create()) return -1;
        return 0;
    }

    if (g_obj.phase == ObjPhase::PollTask) return obj_poll_task(out);
    return 0;
}

}  // namespace cp
