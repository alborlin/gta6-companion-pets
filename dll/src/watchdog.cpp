#include "cp_watchdog.h"
#include "cp_log.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <psapi.h>
#include <windows.h>
#include <dbghelp.h>

namespace cp {
namespace {

std::atomic<ULONGLONG> g_hb_script{0};
std::atomic<ULONGLONG> g_hb_overlay{0};
std::atomic<DWORD> g_tid_script{0};
std::atomic<DWORD> g_tid_overlay{0};
// True while our script tick is running. A stall with it false means the game stopped calling us (pause menu,
// map, loading): that is not a hang and gets no dump.
std::atomic<bool> g_script_busy{false};
std::atomic<bool> g_run{false};
std::atomic<bool> g_hang_dump_done{false};
HANDLE g_thread = nullptr;

constexpr ULONGLONG kStallMs = 2000;
constexpr ULONGLONG kPollMs = 500;
constexpr ULONGLONG kReportCooldownMs = 2000;
constexpr int kMaxReports = 10;

void describe_addr(void* addr, char* out, size_t cap) {
    if (!out || !cap) return;
    out[0] = 0;
    if (!addr) {
        snprintf(out, cap, "null");
        return;
    }
    HMODULE mods[256]{};
    DWORD needed = 0;
    if (!EnumProcessModules(GetCurrentProcess(), mods, sizeof(mods), &needed)) {
        snprintf(out, cap, "%p", addr);
        return;
    }
    int n = static_cast<int>(needed / sizeof(HMODULE));
    auto p = reinterpret_cast<uint8_t*>(addr);
    for (int i = 0; i < n; i++) {
        MODULEINFO mi{};
        if (!GetModuleInformation(GetCurrentProcess(), mods[i], &mi, sizeof(mi))) continue;
        auto lo = reinterpret_cast<uint8_t*>(mi.lpBaseOfDll);
        auto hi = lo + mi.SizeOfImage;
        if (p < lo || p >= hi) continue;
        char name[MAX_PATH]{};
        GetModuleBaseNameA(GetCurrentProcess(), mods[i], name, MAX_PATH);
        snprintf(out, cap, "%s+0x%llX", name, (unsigned long long)(p - lo));
        return;
    }
    snprintf(out, cap, "%p", addr);
}

void write_hang_minidump(DWORD stalled_tid) {
    if (g_hang_dump_done.exchange(true)) return;
    std::wstring dir = dll_directory();
    if (dir.empty()) return;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    wchar_t path[MAX_PATH]{};
    swprintf_s(path, L"%s\\companion-pets-hang-%04d%02d%02d-%02d%02d%02d.dmp", dir.c_str(), t.wYear, t.wMonth,
               t.wDay, t.wHour, t.wMinute, t.wSecond);
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    // No exception pointers — dump the stalled thread's process snapshot.
    (void)stalled_tid;
    MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file, MiniDumpNormal, nullptr, nullptr, nullptr);
    FlushFileBuffers(file);
    CloseHandle(file);
    logi("HANG minidump written");
}

void dump_thread_stack(const char* which, DWORD tid, ULONGLONG stalled_ms) {
    if (!tid) {
        logi("HANG %s stalled %llu ms (tid unknown)", which, (unsigned long long)stalled_ms);
        return;
    }
    HANDLE th = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, tid);
    if (!th) {
        logi("HANG %s stalled %llu ms — OpenThread tid=%lu failed err=%lu", which,
             (unsigned long long)stalled_ms, (unsigned long)tid, GetLastError());
        return;
    }
    DWORD prev = SuspendThread(th);
    if (prev == (DWORD)-1) {
        logi("HANG %s stalled %llu ms — SuspendThread failed err=%lu", which, (unsigned long long)stalled_ms,
             GetLastError());
        CloseHandle(th);
        return;
    }

    CONTEXT ctx{};
    ctx.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
    BOOL got = GetThreadContext(th, &ctx);

    char rip_desc[256]{};
    if (got) {
        describe_addr(reinterpret_cast<void*>(ctx.Rip), rip_desc, sizeof(rip_desc));
        logi("HANG %s stalled %llu ms tid=%lu RIP=%s RSP=0x%016llX", which, (unsigned long long)stalled_ms,
             (unsigned long)tid, rip_desc, (unsigned long long)ctx.Rsp);

        // Raw scan of top ~32 stack qwords for return-looking addresses (module+offset).
        uint64_t stack[32]{};
        SIZE_T got_bytes = 0;
        if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(ctx.Rsp), stack, sizeof(stack),
                              &got_bytes)) {
            int n = static_cast<int>(got_bytes / sizeof(uint64_t));
            int logged = 0;
            for (int i = 0; i < n && logged < 12; i++) {
                if (stack[i] < 0x10000ull) continue;
                char d[256]{};
                describe_addr(reinterpret_cast<void*>(stack[i]), d, sizeof(d));
                // Skip pure pointers with no module name (still log a few for context).
                if (strchr(d, '+') == nullptr && logged > 2) continue;
                logi("HANG %s stack[%d]=%s", which, i, d);
                logged++;
            }
        }
    } else {
        logi("HANG %s stalled %llu ms tid=%lu — GetThreadContext failed err=%lu", which,
             (unsigned long long)stalled_ms, (unsigned long)tid, GetLastError());
    }

    ResumeThread(th);
    CloseHandle(th);
    write_hang_minidump(tid);
}

struct Lane {
    const char* name;
    std::atomic<ULONGLONG>* hb;
    std::atomic<DWORD>* tid;
    std::atomic<bool>* busy;  // null: every stall is a hang
    int reports = 0;
    bool idle_noted = false;
    ULONGLONG last_report = 0;
    bool was_stalled = false;
};

DWORD WINAPI watchdog_main(void*) {
    logi("watchdog: started (stall>%llu ms, poll %llu ms)", (unsigned long long)kStallMs,
         (unsigned long long)kPollMs);
    Lane lanes[2] = {
        {"script", &g_hb_script, &g_tid_script, &g_script_busy},
        {"overlay", &g_hb_overlay, &g_tid_overlay, nullptr},
    };
    while (g_run.load(std::memory_order_acquire)) {
        Sleep(static_cast<DWORD>(kPollMs));
        ULONGLONG now = GetTickCount64();
        for (auto& L : lanes) {
            // The flag first: a tick that has just begun set its time before the flag, so this read sees it.
            const bool busy = !L.busy || L.busy->load(std::memory_order_acquire);
            ULONGLONG hb = L.hb->load(std::memory_order_relaxed);
            if (!hb) continue;  // thread not beating yet
            ULONGLONG stall = hb >= now ? 0 : now - hb;  // a beat after `now` was read is no stall
            if (stall <= kStallMs) {
                L.was_stalled = false;
                if (L.idle_noted) logi("watchdog: %s ticks again", L.name);
                L.idle_noted = false;
                continue;
            }
            if (!busy) {
                if (!L.idle_noted) logi("watchdog: no %s tick for %llu ms (game paused or loading), not a hang", L.name,
                                        (unsigned long long)stall);
                L.idle_noted = true;
                continue;
            }
            if (L.reports >= kMaxReports) continue;
            if (L.last_report && now - L.last_report < kReportCooldownMs) continue;
            L.last_report = now;
            L.reports++;
            L.was_stalled = true;
            dump_thread_stack(L.name, L.tid->load(std::memory_order_relaxed), stall);
        }
    }
    return 0;
}

}  // namespace

void watchdog_beat_script() {
    g_tid_script.store(GetCurrentThreadId(), std::memory_order_relaxed);
    g_hb_script.store(GetTickCount64(), std::memory_order_relaxed);
    g_script_busy.store(true, std::memory_order_release);
}

void watchdog_script_done() { g_script_busy.store(false, std::memory_order_release); }

unsigned long long watchdog_script_age_ms() {
    const ULONGLONG last = g_hb_script.load(std::memory_order_relaxed);
    const ULONGLONG now = GetTickCount64();
    return last && now > last ? now - last : 0;
}

void watchdog_beat_overlay() {
    g_tid_overlay.store(GetCurrentThreadId(), std::memory_order_relaxed);
    g_hb_overlay.store(GetTickCount64(), std::memory_order_relaxed);
}

void watchdog_start() {
    if (g_run.exchange(true)) return;
    g_thread = CreateThread(nullptr, 0, watchdog_main, nullptr, 0, nullptr);
}

void watchdog_stop() {
    g_run.store(false, std::memory_order_release);
    if (g_thread) {
        WaitForSingleObject(g_thread, 2000);
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
}

}  // namespace cp
