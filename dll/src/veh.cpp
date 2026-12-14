#include "cp_veh.h"
#include "cp_log.h"

#include <atomic>
#include <cstdio>
#include <windows.h>
#include <psapi.h>

namespace cp {
namespace {

std::atomic<bool> g_fault{false};
PVOID g_veh = nullptr;
HMODULE g_self = nullptr;

bool addr_in_module(void* addr, HMODULE mod) {
    if (!addr || !mod) return false;
    MODULEINFO mi{};
    if (!GetModuleInformation(GetCurrentProcess(), mod, &mi, sizeof(mi))) return false;
    auto p = reinterpret_cast<uintptr_t>(addr);
    auto lo = reinterpret_cast<uintptr_t>(mi.lpBaseOfDll);
    return p >= lo && p < lo + mi.SizeOfImage;
}

void describe_addr(void* addr, char* out, size_t cap) {
    out[0] = 0;
    if (!addr) {
        snprintf(out, cap, "null");
        return;
    }
    HMODULE mods[256];
    DWORD need = 0;
    if (!EnumProcessModules(GetCurrentProcess(), mods, sizeof(mods), &need)) {
        snprintf(out, cap, "%p", addr);
        return;
    }
    DWORD n = need / sizeof(HMODULE);
    if (n > 256) n = 256;
    auto p = reinterpret_cast<uintptr_t>(addr);
    for (DWORD i = 0; i < n; i++) {
        MODULEINFO mi{};
        if (!GetModuleInformation(GetCurrentProcess(), mods[i], &mi, sizeof(mi))) continue;
        auto lo = reinterpret_cast<uintptr_t>(mi.lpBaseOfDll);
        auto hi = lo + mi.SizeOfImage;
        if (p < lo || p >= hi) continue;
        wchar_t name[MAX_PATH]{};
        GetModuleBaseNameW(GetCurrentProcess(), mods[i], name, MAX_PATH);
        char narrow[MAX_PATH]{};
        WideCharToMultiByte(CP_UTF8, 0, name, -1, narrow, MAX_PATH, nullptr, nullptr);
        snprintf(out, cap, "%s+0x%llX (base %p)", narrow, (unsigned long long)(p - lo), mi.lpBaseOfDll);
        return;
    }
    snprintf(out, cap, "%p (no module)", addr);
}

LONG CALLBACK veh_handler(EXCEPTION_POINTERS* info) {
    if (!info || !info->ExceptionRecord) return EXCEPTION_CONTINUE_SEARCH;
    auto* er = info->ExceptionRecord;
    DWORD code = er->ExceptionCode;
    if (code == EXCEPTION_BREAKPOINT || code == EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;

    const bool serious = code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_ILLEGAL_INSTRUCTION ||
                         code == EXCEPTION_STACK_OVERFLOW || code == EXCEPTION_INT_DIVIDE_BY_ZERO ||
                         code == 0xC0000409 /* STATUS_STACK_BUFFER_OVERRUN */ ||
                         code == 0xE06D7363 /* C++ EH */;
    if (!serious && !(er->ExceptionFlags & EXCEPTION_NONCONTINUABLE)) return EXCEPTION_CONTINUE_SEARCH;

    char where[256];
    describe_addr(er->ExceptionAddress, where, sizeof(where));
    // Sync-log every serious fault (module+offset) then drain — even if IP is outside our DLL.
    logi("VEH fault code=0x%08X addr=%s flags=0x%X", code, where, er->ExceptionFlags);
    if (code == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2) {
        logi("VEH AV op=%llu addr=%p", (unsigned long long)er->ExceptionInformation[0],
             (void*)er->ExceptionInformation[1]);
    }
    log_flush_sync();

    // Only disable ourselves when the faulting IP is inside companion-pets.dll.
    if (!addr_in_module(er->ExceptionAddress, g_self)) return EXCEPTION_CONTINUE_SEARCH;

    logi("VEH — disabling companion-pets (fault inside our module)");
    log_flush_sync();
    g_fault.store(true);
    // Continue search so a surrounding __except can swallow and stand down.
    return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace

void veh_install() {
    if (g_veh) return;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&veh_install), &g_self);
    g_veh = AddVectoredExceptionHandler(1, veh_handler);
    logf("VEH installed (%p) self=%p", g_veh, g_self);
}

void veh_remove() {
    if (!g_veh) return;
    RemoveVectoredExceptionHandler(g_veh);
    g_veh = nullptr;
}

bool mod_disabled_by_fault() { return g_fault.load(); }

void disable_mod_after_fault(const char* where) {
    g_fault.store(true);
    logf("mod disabled after fault at %s", where ? where : "?");
}

}  // namespace cp
