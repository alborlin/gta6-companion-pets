#include "cp_spawn.h"
#include "cp_invoker.h"
#include "cp_log.h"
#include "cp_natives.h"
#include "cp_patterns.h"

#include <windows.h>

#include <cstring>

namespace cp {
namespace {

constexpr uint64_t kPedTask = 0x50C400F33D4A0D55ull;
constexpr int kMaxFrames = 300;

struct Job {
    bool active = false;
    uint64_t holder[4]{};
    int frames = 0;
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
    if (!prog || !rd(prog + 0x148, &tab, 8) || !rd(prog + 0x144, &count, 4)) return 0;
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

uint64_t resolve_strong(uint32_t handle) {
    __try {
        uint8_t* blk = game_tls_block();
        if (!blk) return 0;
        auto ctx = *reinterpret_cast<uint8_t**>(blk + 0x1470);
        uint64_t slots = *reinterpret_cast<uint64_t*>(ctx + 0x1610);
        uint32_t stride = *reinterpret_cast<uint32_t*>(ctx + 0x161C);
        uint64_t v = 0;
        if (!rd(slots + ((handle >> 4) & 0xFFFFFF) * static_cast<uint64_t>(stride), &v, 8)) return 0;
        return v & 0x00FFFFFFFFFFFFFFull;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

}  // namespace

bool spawn_busy() { return g_job.active; }

bool spawn_begin(uint64_t model_key, Vector3 pos, float heading) {
    if (g_job.active) return false;
    if (!patterns_spawn_ready()) {
        logf("spawn_begin: pin/unpin patterns missing");
        return false;
    }
    uint32_t token = token_for(kPedTask);
    if (!token) {
        logf("spawn_begin: no ped task token");
        return false;
    }
    uint64_t cells[14] = {model_key, 0, 0, 0, 1, 0, 1, 0, 0, static_cast<uint32_t>(-15793149), 1, 0, 0, token};
    memcpy(&cells[1], &pos, 16);
    memcpy(&cells[3], &heading, 4);
    native_init(natives::VI_CREATE_PED_ASYNC);
    for (uint64_t c : cells) native_push64(c);
    uint64_t task = native_call()[0];
    memset(g_job.holder, 0, sizeof(g_job.holder));
    if (!readable(task, 0x40) || engine_call(P_PIN, g_job.holder, reinterpret_cast<void*>(task)) ||
        !static_cast<uint32_t>(g_job.holder[0])) {
        logf("spawn_begin: pin failed");
        return false;
    }
    g_job.active = true;
    g_job.frames = 0;
    logf("spawn_begin: task pinned");
    return true;
}

int spawn_poll(Ped* out) {
    if (!g_job.active) return -1;
    g_job.frames++;
    uint64_t q[8] = {};
    uint64_t at = resolve_strong(static_cast<uint32_t>(g_job.holder[0]));
    if (at && rd(at, q, sizeof(q)) && ((q[2] >> 16) & 0xFF) == 5) {
        engine_call(P_UNPIN, g_job.holder, nullptr);
        g_job.active = false;
        if (q[4]) {
            logf("spawn_poll: refused");
            return -1;
        }
        if (out) memcpy(out, &q[5], sizeof(Entity));
        return out && out->valid() ? 1 : -1;
    }
    if (g_job.frames >= kMaxFrames) {
        logf("spawn_poll: timeout (leaving pin to avoid heap corruption)");
        g_job.active = false;
        return -1;
    }
    return 0;
}

}  // namespace cp
