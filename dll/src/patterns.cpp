// Byte patterns for engine pin/unpin helpers (published by ViceHook MIT for build 1.0.2.1).
#include "cp_patterns.h"
#include "cp_log.h"

#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

namespace cp {
namespace {

struct Pattern {
    const char* name;
    const char* bytes;
};

const Pattern kPatterns[P_COUNT] = {
    {"pin", "41 57 41 56 41 54 56 57 53 48 83 EC 38 48 89 D7 8B 05 ? ? ? ?"},
    {"unpin", "41 57 41 56 41 54 56 57 53 48 83 EC 28 83 39 00 48 89 CE"},
};

PatternHit g_found[P_COUNT];

IMAGE_NT_HEADERS64* nt_of(uint8_t* base) {
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    return reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
}

std::vector<uint8_t*> matches(uint8_t* base, const char* bytes) {
    std::vector<int> pat;
    for (const char* s = bytes; *s;) {
        if (*s == ' ') {
            s++;
            continue;
        }
        if (*s == '?') {
            pat.push_back(-1);
            s++;
            continue;
        }
        pat.push_back(static_cast<int>(strtoul(std::string(s, 2).c_str(), nullptr, 16)));
        s += 2;
    }
    std::vector<uint8_t*> out;
    auto nt = nt_of(base);
    auto sec = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++) {
        if (!(sec->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        uint8_t *lo = base + sec->VirtualAddress, *hi = lo + sec->Misc.VirtualSize;
        for (uint8_t* p = lo; p + pat.size() <= hi; p++) {
            size_t k = 0;
            while (k < pat.size() && (pat[k] < 0 || p[k] == pat[k])) k++;
            if (k == pat.size()) {
                out.push_back(p);
                if (out.size() == 16) return out;
            }
        }
    }
    return out;
}

// Resolve one pattern; C++ objects live here (no __try in this frame).
void resolve_one(uint8_t* base, int i) {
    g_found[i] = {};
    auto m = matches(base, kPatterns[i].bytes);
    if (m.size() == 1) {
        g_found[i].at = m[0];
        auto off = static_cast<uintptr_t>(m[0] - base);
        logf("pattern %s -> %p (image+0x%llX)", kPatterns[i].name, m[0], (unsigned long long)off);
    } else {
        logf("pattern %s: %zu matches (need 1) — spawning may be off", kPatterns[i].name, m.size());
    }
}

int resolve_one_seh(uint8_t* base, int i) {
    DWORD code = 0;
    __try {
        resolve_one(base, i);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
    }
    if (code) logf("pattern %s: scan faulted 0x%08X", kPatterns[i].name, code);
    return 0;
}

}  // namespace

void patterns_resolve(uint8_t* base) {
    for (int i = 0; i < P_COUNT; i++) resolve_one_seh(base, i);
}

PatternHit pattern(EnginePattern p) { return g_found[p]; }

bool patterns_spawn_ready() { return g_found[P_PIN].at && g_found[P_UNPIN].at; }

}  // namespace cp
