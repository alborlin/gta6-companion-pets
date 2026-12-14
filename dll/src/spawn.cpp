// Ped spawn for Scarlett 1.0.2.1 (ViceHook SPAWNING.md + spawnlab):
// REQUEST_MODEL → wait HAS_MODEL_LOADED → VI_CREATE_PED_ASYNC → pin → poll status 5.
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
constexpr int kLogEvery = 30;

enum class Phase { Idle, CheckModel, WaitModel, Create, PollTask, Done, Failed };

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
    uint32_t token = 0;
    uint64_t last_status_word = 0;
    Ped result{};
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

void fail_job(const char* why) {
    logf("spawn FAIL: %s (model=0x%016llX label=%s frames=%d)", why, (unsigned long long)g_job.model,
         g_job.label, g_job.frames);
    if (g_job.model) {
        __try {
            natives::set_model_no_longer_needed(g_job.model);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    // Leave pin if task was pinned mid-flight — safer than unpin on unknown status (SPAWNING.md).
    g_job.phase = Phase::Failed;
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
    g_job.phase = Phase::PollTask;
    g_job.frames = 0;
    g_job.last_status_word = 0;
    return true;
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
        engine_call(P_UNPIN, g_job.holder, nullptr);
        logf("spawn poll: status=5 unpin issued");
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
        logf("spawn poll: ped a=%016llX b=%016llX DOES_ENTITY_EXIST=%d", (unsigned long long)ped.a,
             (unsigned long long)ped.b, (int)exists);
        if (!exists) {
            fail_job("entity missing after status 5");
            return -1;
        }
        if (g_job.model) natives::set_model_no_longer_needed(g_job.model);
        g_job.result = ped;
        g_job.phase = Phase::Done;
        if (out) *out = ped;
        logf("spawn OK: %s", g_job.label);
        return 1;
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
    if (g_job.phase == Phase::Idle) return;
    logf("spawn cancel (was phase=%d)", (int)g_job.phase);
    g_job = {};
}

bool spawn_request(uint64_t model_key, Vector3 pos, float heading, SpawnKind kind, const char* label) {
    if (spawn_busy()) {
        logf("spawn_request ignored — already busy (phase=%d)", (int)g_job.phase);
        return false;
    }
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

    return 0;
}

}  // namespace cp
