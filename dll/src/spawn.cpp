// Ped spawn for Scarlett 1.0.2.1 (ViceHook SPAWNING.md + spawnlab):
// REQUEST_MODEL → wait HAS_MODEL_LOADED → VI_CREATE_PED_ASYNC → pin → poll status 5
// → keep pin → visibility/component fixups → wait IS_PED_READY_TO_RENDER → transfer
// live pin to dismiss (unpin + DELETE_ENTITY only on dismiss, never with a lost handle).
// There is no true sync CREATE_PED on this build.

#include "cp_spawn.h"
#include "cp_invoker.h"
#include "cp_log.h"
#include "cp_natives.h"
#include "cp_overlay.h"
#include "cp_pet.h"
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
    uint32_t pin_handle = 0;  // immutable copy of holder[0] at pin time — never lose before unpin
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

// Ped stays pinned after spawn OK until dismiss unpins (DELETE_PED on a pinned ped hard-crashes).
uint32_t g_live_pin_handle = 0;
bool g_live_pinned = false;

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

void live_unpin() {
    if (!g_live_pinned) return;
    uint32_t h = g_live_pin_handle;
    uint64_t holder[4] = {h, 0, 0, 0};
    engine_call(P_UNPIN, holder, nullptr);
    logi("spawn: live unpin issued (handle=0x%08X)", (unsigned)h);
    g_live_pinned = false;
    g_live_pin_handle = 0;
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
    // Always unpin with the saved pin_handle — holder[0] can be zeroed by the engine
    // during poll, which previously produced "unpin issued (handle=0x00000000)" and left
    // the ped pinned → DELETE_PED then hard-crashed.
    uint32_t h = g_job.pin_handle ? g_job.pin_handle : static_cast<uint32_t>(g_job.holder[0]);
    uint64_t holder[4] = {h, 0, 0, 0};
    engine_call(P_UNPIN, holder, nullptr);
    g_job.still_pinned = false;
    logi("spawn: unpin issued (handle=0x%08X holder0=0x%08X)", (unsigned)h,
         (unsigned)g_job.holder[0]);
    g_job.pin_handle = 0;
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
    // Always release a live pin on fail so the slot can recycle.
    if (g_job.still_pinned) unpin_if_needed();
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
    g_job.pin_handle = static_cast<uint32_t>(g_job.holder[0]);
    g_job.still_pinned = true;
    g_job.phase = Phase::PollTask;
    g_job.frames = 0;
    g_job.last_status_word = 0;
    return true;
}

int finish_ready(Ped* out) {
    // Transfer pin ownership to the live-ped slot — do NOT unpin here.
    // DELETE_PED on a still-pinned ped hard-crashes; dismiss must unpin first.
    if (g_job.still_pinned) {
        if (g_live_pinned) {
            logi("spawn: replacing previous live pin 0x%08X before transfer", (unsigned)g_live_pin_handle);
            live_unpin();
        }
        g_live_pin_handle = g_job.pin_handle ? g_job.pin_handle : static_cast<uint32_t>(g_job.holder[0]);
        g_live_pinned = g_live_pin_handle != 0;
        g_job.still_pinned = false;
        logi("spawn: transferred live pin handle=0x%08X (kept until dismiss)", (unsigned)g_live_pin_handle);
        g_job.pin_handle = 0;
    }
    log_ped_diag("final", g_job.result);
    if (g_job.model) natives::set_model_no_longer_needed(g_job.model);
    g_job.phase = Phase::Done;
    if (out) *out = g_job.result;
    logi("spawn OK: %s (ready_frames=%d) ped a=%016llX b=%016llX", g_job.label, g_job.ready_frames,
         (unsigned long long)g_job.result.a, (unsigned long long)g_job.result.b);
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
    // reuses a live CREATE_PED task pointer. Does NOT clear g_live_pin_* (owned by dismiss).
    const auto was = g_job.phase;
    if (was != Phase::Idle) logf("spawn cancel (was phase=%d)", (int)was);
    if (g_job.still_pinned) unpin_if_needed();
    memset(g_job.holder, 0, sizeof(g_job.holder));
    g_job.still_pinned = false;
    g_job.pin_handle = 0;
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

bool spawn_live_pinned() { return g_live_pinned && g_live_pin_handle != 0; }
uint32_t spawn_live_pin_handle() { return g_live_pin_handle; }
void spawn_unpin_live() { live_unpin(); }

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

// --- Handing over an item. How VI_GIVE_ITEM_TO_PED_ASYNC wants to be called was learned from worldsmith by
// worldsmithh (https://git.gtahub.st/WorldSmith/WorldSmithTrainerVI); this is our own implementation.
namespace {
constexpr uint64_t kIntTask = 0x8DD851918FCDCCA4ull;  // the kind of task the call returns
constexpr int kGiveWaitFrames = 120;
Ped g_give_ped{};
uint32_t g_give_weapon = 0;
uint32_t g_give_pin = 0;
int g_give_frames = 0;
uint32_t g_give_before = 0;  // what was in the hand when asking
bool g_give_second = false;  // the second way of asking is in use

void give_unpin() {
    if (!g_give_pin) return;
    uint64_t holder[4] = {g_give_pin, 0, 0, 0};
    engine_call(P_UNPIN, holder, nullptr);
    g_give_pin = 0;
}

bool give_ask() {
    const uint32_t token = patterns_spawn_ready() ? token_for(kIntTask) : 0;
    if (!token) {
        logf("give: no task token");
        return false;
    }
    const uint64_t cells[10] = {g_give_ped.a, g_give_ped.b, 0, 0, g_give_weapon, 0xFFFFFFFF00000002ull,
                                static_cast<uint64_t>(natives::joaat("default")) << 32,
                                g_give_second ? 2ull << 32 : 0ull, 0, token};
    native_init(natives::VI_GIVE_ITEM_TO_PED_ASYNC);
    for (uint64_t c : cells) native_push64(c);
    const uint64_t task = native_call()[0];
    if (native_last_fault() != 0 || !readable(task, 0x40)) {
        logf("give: call failed fault=%u task=0x%llX", native_last_fault(), (unsigned long long)task);
        return false;
    }
    uint64_t holder[4]{};
    const DWORD pin = engine_call(P_PIN, holder, reinterpret_cast<void*>(task));
    if (pin == 0) g_give_pin = static_cast<uint32_t>(holder[0]);
    else logf("give: pin fault=0x%08X", pin);
    g_give_frames = 0;
    logf("give: weapon %08X asked for (way %d)", g_give_weapon, g_give_second ? 2 : 1);
    return true;
}

void give_log_task() {
    uint64_t q[8]{};
    const uint64_t at = g_give_pin ? resolve_strong(g_give_pin) : 0;
    if (at && rd(at, q, sizeof(q)))
        logf("give: task %016llX %016llX %016llX %016llX | %016llX %016llX %016llX %016llX", q[0], q[1], q[2], q[3], q[4],
             q[5], q[6], q[7]);
}

void give_done(const char* how) {
    logf("give: weapon %08X %s after %d frames", g_give_weapon, how, g_give_frames);
    give_log_task();
    give_unpin();
    g_give_weapon = 0;
}
}  // namespace

bool give_weapon(Ped ped, uint32_t weapon) {
    if (g_give_weapon) return g_give_weapon == weapon;  // one at a time; asked for already is fine
    if (!natives::weapon_valid(weapon)) {
        logf("give: weapon %08X is not in this game", weapon);
        return false;
    }
    const uint32_t held = natives::held_weapon(ped);
    if (held && natives::weapon_group(held) == natives::weapon_group(weapon)) return true;  // has one in hand
    g_give_ped = ped;
    g_give_weapon = weapon;
    g_give_second = false;
    g_give_before = held;
    if (give_ask()) return true;
    g_give_weapon = 0;
    return false;
}

void give_weapon_tick() {
    if (!g_give_weapon) return;
    ++g_give_frames;
    if (!natives::does_exist(g_give_ped)) return give_done("ped gone");
    // A thrown toy may still count as owned, so leave the game some frames to hand over the new one.
    if (g_give_frames > 20 && natives::has_weapon(g_give_ped, g_give_weapon)) {
        natives::equip_weapon(g_give_ped, g_give_weapon);
        return give_done("given and equipped");
    }
    // The game may hand over a variant with an id of its own: a toy in the hand is what counts.
    if (g_give_frames > 20) {
        const uint32_t held = natives::held_weapon(g_give_ped);
        if (held && held != g_give_before && natives::weapon_group(held) == natives::weapon_group(g_give_weapon)) return give_done("given as a variant, in hand");
    }
    if (g_give_frames <= kGiveWaitFrames) return;
    if (!g_give_second) {
        give_log_task();
        give_unpin();
        g_give_second = true;
        if (give_ask()) return;
    }
    give_done("not given");
    overlay_toast(pet_settings().lang_enum() == Lang::Tr ? "Oyun disk vermedi" : "The game gave no disc");
}

// --- Looks. The calls and their order were learned from worldsmith by worldsmithh, like the one above; own implementation.
namespace {
constexpr uint64_t kOutfitTask = 0xFB5F29C7C0D2C90Full;
constexpr int kLookWaitFrames = 600;
Ped g_look_ped{};
uint32_t g_look = 0, g_look_pin = 0;
int g_look_frames = 0;

void look_done(const char* how) {
    logf("look: %08X %s after %d frames, wears %08X now", g_look, how, g_look_frames,
         natives::does_exist(g_look_ped) ? natives::equipped_look(g_look_ped) : 0u);
    if (g_look_pin) {
        uint64_t holder[4] = {g_look_pin, 0, 0, 0};
        engine_call(P_UNPIN, holder, nullptr);
    }
    g_look = g_look_pin = 0;
}
}  // namespace

bool look_busy() { return g_look != 0; }

bool wear_look(Ped ped, uint32_t look) {
    if (g_look || !look) return false;
    const uint32_t token = patterns_spawn_ready() ? token_for(kOutfitTask) : 0;
    if (!token) {
        logf("look: no task token");
        return false;
    }
    native_init(natives::REQUEST_OUTFIT_FROM_PED);
    for (uint64_t c : {ped.a, ped.b, uint64_t{look}, uint64_t{0}, uint64_t{token}}) native_push64(c);
    const uint64_t task = native_call()[0];
    if (native_last_fault() != 0 || !readable(task, 0x40)) {
        logf("look: call failed fault=%u task=0x%llX", native_last_fault(), (unsigned long long)task);
        return false;
    }
    uint64_t holder[4]{};
    if (engine_call(P_PIN, holder, reinterpret_cast<void*>(task)) != 0 || !static_cast<uint32_t>(holder[0])) {
        logf("look: pin failed");
        return false;
    }
    g_look_pin = static_cast<uint32_t>(holder[0]);
    g_look_ped = ped;
    g_look = look;
    g_look_frames = 0;
    return true;
}

void look_tick() {
    if (!g_look) return;
    ++g_look_frames;
    uint64_t q[8]{};
    const uint64_t at = resolve_strong(g_look_pin);
    const bool read = at && rd(at, q, sizeof(q));
    const bool ready = read && ((q[2] >> 16) & 0xFF) == 5;
    const bool exists = natives::does_exist(g_look_ped);
    if (!ready) {
        // Also for a ped that is gone: the outfit has to be released once it has come.
        if (g_look_frames > kLookWaitFrames) look_done("did not load");
        return;
    }
    const uint64_t outfit[2] = {q[5], q[6] & 0xFFFFFFFFull};
    if (q[4] || !static_cast<uint32_t>(outfit[0])) return look_done("was refused");
    bool ok = false;
    if (exists) {
        native_init(natives::APPLY_INVENTORY_ITEM_TO_PED);
        for (uint64_t c : {g_look_ped.a, g_look_ped.b, outfit[0], outfit[1], uint64_t{0}}) native_push64(c);
        ok = (native_call()[0] & 0xFF) != 0 && native_last_fault() == 0;
    }
    native_init(natives::RELEASE_OUTFIT);
    native_push64(outfit[0]);
    native_push64(outfit[1]);
    native_call();
    look_done(ok ? "put on" : "not put on");
}

}  // namespace cp
