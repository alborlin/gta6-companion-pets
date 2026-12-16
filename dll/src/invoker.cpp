// Standalone native invoker for Larp mods\ DLLs.
// Algorithm publicly documented by ViceHook (MIT): exception-table scan for
// handler ids, MinHook on PLAYER_PED_ID for a per-frame script tick.
// Native ids from ScriptHook VI NativeDB (CC BY 4.0).
// Load pattern studied from worldsmith by worldsmithh (GPL) — no code copied.
//
// v0.1.1: never treat larp.exe / victory.exe (host rename during mods::load_all)
// as the game image. Larp-Ayran maps the Xbox Scarlett title later as
// larp-image-<hash>.dll (PDB game_scarlett_master.pdb). Wait for that layer +
// settle, SEH every step, fail soft if pdata/handlers don't match (retail-PC
// ViceHook patterns may not apply to Scarlett recompilation).

#include "cp_invoker.h"
#include "cp_log.h"
#include "cp_natives.h"
#include "cp_patterns.h"
#include "cp_veh.h"

#include <MinHook.h>
#include <intrin.h>
#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace cp {
namespace {

uint8_t* g_base = nullptr;
std::unordered_map<uint64_t, void*> g_natives;
NativeHandler g_origPlayerPedId = nullptr;
NativeHandler g_frameCount = nullptr;
NativeHandler g_thisThread = nullptr;
std::atomic<bool> g_ready{false};
std::atomic<bool> g_ticking{false};
std::atomic<bool> g_stoodDown{false};
DWORD g_tickThread = 0;
int64_t g_lastFrame = -1;
int64_t g_chosen = -1;
int64_t g_chosenSeen = 0;
int64_t g_electStart = -1;
constexpr int kElectFrames = 90;
constexpr int kLostFrames = 180;
constexpr int kRateFrames = 120;  // how often the chosen thread is compared with the others
int64_t g_rateStart = -1;
int g_slowWindows = 0;

struct Seen {
    int64_t id;
    int frames;
    int64_t last;
};
std::vector<Seen> g_seen;

TickFn g_tick = nullptr;

uint64_t g_args[32];
uint64_t g_ret[16];
int g_argc = 0;
uint64_t g_id = 0;

thread_local bool t_ours = false;

Config g_cfg{};
wchar_t g_imageName[MAX_PATH] = L"";
char g_imageRule[64] = "";

const wchar_t* kImagePrefixes[] = {L"victory-image-", L"darner-image-", L"larp-image-"};

IMAGE_NT_HEADERS64* nt_of(uint8_t* base) {
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    return reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
}

// Scarlett title PDB (rhaihook / Larp play.log: game_scarlett_master.exe).
// Also accept game_*_master.pdb as a soft fallback for other layer builds.
bool is_game_pdb_name(const char* path, size_t len) {
    size_t at = len;
    while (at && path[at - 1] != '\\' && path[at - 1] != '/') at--;
    const char* name = path + at;
    size_t n = len - at;
    if (n == sizeof("game_scarlett_master.pdb") - 1 &&
        _strnicmp(name, "game_scarlett_master.pdb", n) == 0)
        return true;
    constexpr char kHead[] = "game_", kTail[] = "_master.pdb";
    size_t h = sizeof(kHead) - 1, t = sizeof(kTail) - 1;
    return n > h + t && _strnicmp(name, kHead, h) == 0 && _stricmp(name + n - t, kTail) == 0;
}

// Xbox Series 1.0.2.1 PE TimeDateStamp (rhaihook KNOWN_BUILD). Informational only.
constexpr DWORD kScarlettKnownBuild = 1794606036u;

DWORD pe_timestamp_seh(uint8_t* base) {
    __try {
        return nt_of(base)->FileHeader.TimeDateStamp;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

// SEH leaf: no C++ objects with destructors.
bool names_game_pdb_seh(uint8_t* base) {
    __try {
        auto nt = nt_of(base);
        DWORD imageSize = nt->OptionalHeader.SizeOfImage;
        auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
        if (!dir.VirtualAddress || uint64_t(dir.VirtualAddress) + dir.Size > imageSize) return false;
        auto entry = reinterpret_cast<IMAGE_DEBUG_DIRECTORY*>(base + dir.VirtualAddress);
        for (DWORD i = 0; i < dir.Size / sizeof(IMAGE_DEBUG_DIRECTORY); i++, entry++) {
            DWORD rva = entry->AddressOfRawData, n = entry->SizeOfData;
            if (entry->Type != IMAGE_DEBUG_TYPE_CODEVIEW || !rva || n <= 24 || uint64_t(rva) + n > imageSize ||
                memcmp(base + rva, "RSDS", 4) != 0)
                continue;
            auto path = reinterpret_cast<const char*>(base + rva + 24);
            size_t len = strnlen(path, n - 24);
            if (is_game_pdb_name(path, len)) return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return false;
}

bool process_looks_like_larp() {
    wchar_t name[MAX_PATH]{};
    GetModuleBaseNameW(GetCurrentProcess(), GetModuleHandleW(nullptr), name, MAX_PATH);
    return _wcsnicmp(name, L"larp", 4) == 0;
}

struct FoundImage {
    uint8_t* base = nullptr;
    DWORD size = 0;
    wchar_t name[MAX_PATH]{};
    char rule[64]{};
};

DWORD image_size_seh(uint8_t* base) {
    __try {
        return nt_of(base)->OptionalHeader.SizeOfImage;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

// Larp maps the title as larp-image-<hash>.dll AFTER mods::load_all.
// Never treat larp.exe (the host) as the game image — scanning/hooking it crashes.
FoundImage find_layer_image() {
    FoundImage best{};
    HMODULE mods[1024];
    DWORD need = 0;
    if (!EnumProcessModules(GetCurrentProcess(), mods, sizeof(mods), &need)) return best;
    DWORD nmods = need / static_cast<DWORD>(sizeof(HMODULE));
    if (nmods > 1024) nmods = 1024;
    for (DWORD i = 0; i < nmods; i++) {
        auto base = reinterpret_cast<uint8_t*>(mods[i]);
        wchar_t name[MAX_PATH]{};
        if (!GetModuleBaseNameW(GetCurrentProcess(), mods[i], name, MAX_PATH)) continue;
        const char* rule = nullptr;
        if (names_game_pdb_seh(base)) rule = "pdb";
        for (const wchar_t* p : kImagePrefixes)
            if (!rule && _wcsnicmp(name, p, wcslen(p)) == 0) rule = "layer-name";
        if (!rule) continue;
        DWORD size = image_size_seh(base);
        if (!size) continue;
        if (size > best.size) {
            best.base = base;
            best.size = size;
            wcscpy_s(best.name, name);
            strcpy_s(best.rule, rule);
        }
    }
    return best;
}

void log_module_snapshot() {
    HMODULE mods[256];
    DWORD need = 0;
    if (!EnumProcessModules(GetCurrentProcess(), mods, sizeof(mods), &need)) {
        logf("EnumProcessModules failed");
        return;
    }
    DWORD n = need / sizeof(HMODULE);
    if (n > 256) n = 256;
    logf("module snapshot (%u modules):", n);
    for (DWORD i = 0; i < n; i++) {
        MODULEINFO mi{};
        wchar_t name[MAX_PATH]{};
        GetModuleInformation(GetCurrentProcess(), mods[i], &mi, sizeof(mi));
        GetModuleBaseNameW(GetCurrentProcess(), mods[i], name, MAX_PATH);
        char narrow[MAX_PATH]{};
        WideCharToMultiByte(CP_UTF8, 0, name, -1, narrow, MAX_PATH, nullptr, nullptr);
        logf("  %s base=%p size=0x%X", narrow, mi.lpBaseOfDll, mi.SizeOfImage);
    }
}

size_t pdata_count_seh(uint8_t* base) {
    __try {
        auto nt = nt_of(base);
        auto& pd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
        return pd.Size / sizeof(RUNTIME_FUNCTION);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

IMAGE_SECTION_HEADER* text_of(uint8_t* base) {
    auto nt = nt_of(base);
    auto sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (memcmp(sec[i].Name, ".text", 6) == 0) return &sec[i];
    return nullptr;
}

// ViceHook-style exception-table native handler scan.
size_t scan_natives() {
    auto nt = nt_of(g_base);
    auto& pd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    auto funcs = reinterpret_cast<RUNTIME_FUNCTION*>(g_base + pd.VirtualAddress);
    size_t count = pd.Size / sizeof(RUNTIME_FUNCTION);
    auto text = text_of(g_base);
    if (!text) {
        logf("scan_natives: no .text section");
        return 0;
    }
    uint32_t t0 = text->VirtualAddress, t1 = t0 + text->Misc.VirtualSize;
    logf("scan_natives: pdata_entries=%zu .text=[0x%X,0x%X)", count, t0, t1);
    std::unordered_map<uint64_t, int> seen;
    g_natives.clear();
    for (size_t i = 0; i < count; i++) {
        uint32_t begin = funcs[i].BeginAddress, end = funcs[i].EndAddress;
        if (begin < t0 || end > t1 || end - begin < 0x10) continue;
        uint8_t* f = g_base + begin;
        uint32_t span = end - begin;
        uint32_t len = span > 0x50u ? 0x50u : span;
        for (uint32_t o = 0; o + 4 <= len; o++) {
            if (f[o] != 0x83 || f[o + 1] != 0x79 || f[o + 2] != 0x10 || f[o + 3] != 0x00) continue;
            uint8_t* tgt = nullptr;
            for (uint32_t k = o + 4; k < o + 16 && k + 6 <= end - begin; k++) {
                if (f[k] == 0x78) {
                    tgt = f + k + 2 + static_cast<int8_t>(f[k + 1]);
                    break;
                }
                if (f[k] == 0x0F && f[k + 1] == 0x88) {
                    tgt = f + k + 6 + *reinterpret_cast<int32_t*>(f + k + 2);
                    break;
                }
            }
            if (!tgt || tgt < g_base + t0 || tgt + 24 > g_base + t1) break;
            for (int k = 0; k < 14; k++) {
                if ((tgt[k] == 0x48 || tgt[k] == 0x49) && tgt[k + 1] >= 0xB8 && tgt[k + 1] <= 0xBF) {
                    uint64_t id = *reinterpret_cast<uint64_t*>(tgt + k + 2);
                    if (++seen[id] == 1) g_natives[id] = f;
                    else g_natives.erase(id);
                    break;
                }
            }
            break;
        }
    }
    return g_natives.size();
}

// SEH leaf around scan — no C++ locals with destructors here.
size_t scan_natives_guarded() {
    size_t n = 0;
    DWORD code = 0;
    __try {
        n = scan_natives();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
        n = 0;
    }
    if (code) {
        logf("scan_natives faulted 0x%08X — unsupported build; standing down", code);
        disable_mod_after_fault("scan_natives");
        // Do not touch g_natives further if it may be mid-mutation; abandon.
        g_stoodDown = true;
        g_base = nullptr;
    }
    return n;
}

int64_t call_int(NativeHandler h) {
    uint64_t ret[4] = {};
    NativeContext ctx{nullptr, ret, 0, 1};
    __try {
        h(&ctx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return static_cast<int64_t>(static_cast<int32_t>(ret[0]));
}

void count_thread(int64_t frame, int64_t thread) {
    auto it = std::find_if(g_seen.begin(), g_seen.end(), [&](const Seen& s) { return s.id == thread; });
    if (it == g_seen.end()) g_seen.push_back({thread, 1, frame});
    else if (it->last != frame) {
        it->frames++;
        it->last = frame;
    }
}

const Seen& busiest() {
    return *std::max_element(g_seen.begin(), g_seen.end(), [](const Seen& x, const Seen& y) {
        return x.frames != y.frames ? x.frames < y.frames : x.id > y.id;
    });
}

// The chosen thread may go on but call the native only a few times a second, which makes the whole mod slow. Move to a
// clearly busier one, after two slow windows in a row.
void check_rate(int64_t frame) {
    if (g_rateStart < 0 || frame < g_rateStart) {
        g_rateStart = frame;
        g_seen.clear();
        return;
    }
    if (frame - g_rateStart < kRateFrames) return;
    const int64_t span = frame - g_rateStart;
    int mine = 0;
    for (const Seen& s : g_seen)
        if (s.id == g_chosen) mine = s.frames;
    if (!g_seen.empty()) {
        const Seen best = busiest();
        const bool slow = mine * 2 < span && best.id != g_chosen && best.frames > mine * 2 + 10;
        g_slowWindows = slow ? g_slowWindows + 1 : 0;
        if (g_slowWindows >= 2) {
            logf("script thread %lld is slow (%d of %lld frames), moving to %lld (%d)", (long long)g_chosen, mine,
                 (long long)span, (long long)best.id, best.frames);
            g_chosen = best.id;
            g_chosenSeen = frame;
            g_slowWindows = 0;
        } else if (mine * 4 < span) {
            static int64_t logged = -100000;
            if (frame < logged || frame - logged > 1800) {
                logged = frame;
                logf("script thread %lld runs on %d of %lld frames, busiest is %lld with %d", (long long)g_chosen, mine,
                     (long long)span, (long long)best.id, best.frames);
            }
        }
    }
    g_rateStart = frame;
    g_seen.clear();
}

bool elected(int64_t frame, int64_t thread) {
    if (g_chosen >= 0) {
        if (thread == g_chosen) {
            g_chosenSeen = frame;
            return true;
        }
        if (frame - g_chosenSeen < kLostFrames) return false;
        logf("script thread %lld stopped; re-electing", (long long)g_chosen);
        g_chosen = -1;
        g_electStart = -1;
    }
    if (g_electStart < 0 || frame < g_electStart) {  // the frame counter starts again after a load
        g_electStart = frame;
        g_seen.clear();
        count_thread(frame, thread);
    }
    if (frame - g_electStart < kElectFrames || g_seen.empty()) return false;
    g_chosen = busiest().id;
    g_chosenSeen = frame;
    g_rateStart = -1;
    g_slowWindows = 0;
    logf("elected script thread %lld", (long long)g_chosen);
    return g_chosen == thread;
}

void on_tick_body() {
    if (!g_frameCount || !g_thisThread) return;
    int64_t frame = call_int(g_frameCount);
    int64_t thread = call_int(g_thisThread);
    if (thread <= 0) return;
    count_thread(frame, thread);  // every caller, also after this frame's tick: else the early ones look busier
    if (g_chosen >= 0) check_rate(frame);
    if (frame == g_lastFrame || !elected(frame, thread)) return;
    g_lastFrame = frame;
    g_tickThread = GetCurrentThreadId();
    if (g_tick) g_tick();
    g_tickThread = 0;
}

void on_tick() {
    DWORD code = 0;
    __try {
        on_tick_body();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
    }
    if (code) {
        logf("tick faulted 0x%08X — disabling", code);
        disable_mod_after_fault("on_tick");
        g_stoodDown = true;
        g_ready = false;
    }
}

void hk_player_ped_id(NativeContext* ctx) {
    // Fast path: never lock, wait, or call into the overlay thread from this detour.
    // Nested / concurrent PLAYER_PED_ID calls skip the tick (atomic gate only).
    if (g_ready.load(std::memory_order_relaxed) && !g_stoodDown.load(std::memory_order_relaxed) &&
        !mod_disabled_by_fault()) {
        bool idle = false;
        if (ctx && ctx->argc >= 0 && g_ticking.compare_exchange_strong(idle, true, std::memory_order_acq_rel)) {
            t_ours = true;
            on_tick();
            t_ours = false;
            g_ticking.store(false, std::memory_order_release);
        }
    }
    if (g_origPlayerPedId) g_origPlayerPedId(ctx);
}

bool install_hooks() {
    auto ped = g_natives.find(natives::PLAYER_PED_ID);
    auto frames = g_natives.find(natives::GET_FRAME_COUNT);
    auto thread = g_natives.find(natives::GET_ID_OF_THIS_THREAD);
    logf("native PLAYER_PED_ID %s @ %p", ped == g_natives.end() ? "MISSING" : "ok",
         ped == g_natives.end() ? nullptr : ped->second);
    logf("native GET_FRAME_COUNT %s @ %p", frames == g_natives.end() ? "MISSING" : "ok",
         frames == g_natives.end() ? nullptr : frames->second);
    logf("native GET_ID_OF_THIS_THREAD %s @ %p", thread == g_natives.end() ? "MISSING" : "ok",
         thread == g_natives.end() ? nullptr : thread->second);
    if (ped == g_natives.end() || frames == g_natives.end() || thread == g_natives.end()) {
        logf("required natives missing — unsupported build; staying off");
        g_stoodDown = true;
        return false;
    }
    g_frameCount = reinterpret_cast<NativeHandler>(frames->second);
    g_thisThread = reinterpret_cast<NativeHandler>(thread->second);

    MH_STATUS st = MH_Initialize();
    logf("MinHook init -> %d", (int)st);
    if (st != MH_OK) {
        g_stoodDown = true;
        return false;
    }
    void* target = ped->second;
    void* orig = nullptr;
    st = MH_CreateHook(target, reinterpret_cast<void*>(&hk_player_ped_id), &orig);
    logf("MH_CreateHook PLAYER_PED_ID target=%p -> %d", target, (int)st);
    if (st != MH_OK) {
        g_stoodDown = true;
        return false;
    }
    g_origPlayerPedId = reinterpret_cast<NativeHandler>(orig);
    st = MH_EnableHook(target);
    logf("MH_EnableHook -> %d", (int)st);
    if (st != MH_OK) {
        g_stoodDown = true;
        return false;
    }
    ped->second = reinterpret_cast<void*>(g_origPlayerPedId);
    return true;
}

int install_hooks_seh() {
    int ok = 0;
    DWORD code = 0;
    __try {
        ok = install_hooks() ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
        ok = 0;
    }
    if (code) {
        logf("install_hooks faulted 0x%08X — staying off", code);
        disable_mod_after_fault("install_hooks");
        g_stoodDown = true;
    }
    return ok;
}

void patterns_resolve_seh(uint8_t* base) {
    DWORD code = 0;
    __try {
        patterns_resolve(base);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
    }
    if (code) {
        logf("patterns_resolve faulted 0x%08X", code);
        disable_mod_after_fault("patterns");
    }
}

// Worker body (may use C++ objects). Called from SEH wrapper.
DWORD start_thread_body() {
    logf("invoker worker begin (boot_delay=%us settle=%us safe=%d)", g_cfg.boot_delay_s,
         g_cfg.title_settle_s, (int)g_cfg.safe_mode);
    wchar_t host[MAX_PATH]{};
    GetModuleBaseNameW(GetCurrentProcess(), GetModuleHandleW(nullptr), host, MAX_PATH);
    logfw("host module name: ", host);
    if (process_looks_like_larp() || _wcsnicmp(host, L"victory", 7) == 0)
        logf("host is larp/victory — mods load on main thread BEFORE run::run; "
             "waiting for Scarlett title layer (larp-image-* / game_scarlett_master.pdb)");
    log_module_snapshot();

    if (g_cfg.boot_delay_s) {
        logf("sleeping %u s before title search (game not running at DllMain)", g_cfg.boot_delay_s);
        Sleep(g_cfg.boot_delay_s * 1000u);
    }
    if (mod_disabled_by_fault()) {
        logf("fault during boot delay; aborting");
        return 0;
    }

    const unsigned max_iters = g_cfg.image_wait_s * 10;  // 100ms steps
    FoundImage img{};
    for (unsigned i = 0; i < max_iters; i++) {
        if (mod_disabled_by_fault()) {
            logf("fault while waiting for title; aborting");
            return 0;
        }
        img = find_layer_image();
        if (img.base && img.size >= (64u << 20)) {
            DWORD ts = pe_timestamp_seh(img.base);
            logfw("title candidate: ", img.name);
            logf("  rule=%s base=%p size=0x%X pdata_entries=%zu pe_timestamp=%u%s", img.rule, img.base,
                 img.size, pdata_count_seh(img.base), ts,
                 ts == kScarlettKnownBuild ? " (known Scarlett 1.0.2.1)" : "");
            break;
        }
        if (i % 50 == 0)
            logf("waiting for title (larp-/victory-/darner-image-* or game_scarlett_master.pdb)... %us",
                 i / 10);
        img = {};
        Sleep(100);
    }
    if (!img.base) {
        logf("no Scarlett/layer title image after %u s — unsupported / not ready; staying off (no hooks)",
             g_cfg.image_wait_s);
        log_module_snapshot();
        g_stoodDown = true;
        return 0;
    }

    if (g_cfg.title_settle_s) {
        logf("title sighted — settling %u s before scan (run::run / HLE still booting)",
             g_cfg.title_settle_s);
        Sleep(g_cfg.title_settle_s * 1000u);
        // Re-resolve in case the module was remapped.
        FoundImage again = find_layer_image();
        if (again.base && again.size >= (64u << 20)) img = again;
    }
    if (mod_disabled_by_fault()) {
        logf("fault during title settle; aborting");
        return 0;
    }

    g_base = img.base;
    wcscpy_s(g_imageName, img.name);
    strcpy_s(g_imageRule, img.rule);
    logfw("using title image: ", g_imageName);
    logf("base=%p size=0x%X rule=%s pe_timestamp=%u", g_base, img.size, g_imageRule,
         pe_timestamp_seh(g_base));

    size_t natives = scan_natives_guarded();
    logf("natives bound: %zu", natives);
    if (natives < 1000 || mod_disabled_by_fault() || g_stoodDown.load()) {
        logf("handler scan insufficient or faulted — unsupported build "
             "(Scarlett recompilation may not match ViceHook pdata prologue); staying off");
        g_stoodDown = true;
        g_base = nullptr;
        return 0;
    }

    patterns_resolve_seh(g_base);
    logf("spawn patterns ready=%d (retail-PC pin/unpin often miss on Scarlett — spawn may be off)",
         (int)patterns_spawn_ready());

    if (g_cfg.safe_mode) {
        logf("SAFE MODE: probe complete; not installing hooks");
        g_stoodDown = true;
        return 0;
    }
    if (mod_disabled_by_fault()) {
        logf("fault before hook; staying off");
        g_stoodDown = true;
        return 0;
    }

    if (!install_hooks_seh()) return 0;

    g_ready = true;
    logf("invoker ready; tick on PLAYER_PED_ID");
    return 1;
}

DWORD WINAPI start_thread(void*) {
    DWORD rc = 0;
    DWORD code = 0;
    __try {
        rc = start_thread_body();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
        rc = 0;
    }
    if (code) {
        logf("invoker worker top-level fault 0x%08X", code);
        disable_mod_after_fault("start_thread");
        g_stoodDown = true;
    }
    return rc;
}

// TLS script program discovery (ViceHook spawn.cpp public method).
int g_tls_slot = -1;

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

bool in_game(uint64_t p) {
    if (!g_base || p < reinterpret_cast<uint64_t>(g_base)) return false;
    return p < reinterpret_cast<uint64_t>(g_base) + nt_of(g_base)->OptionalHeader.SizeOfImage;
}

uint8_t* block_at(int slot) {
    uint64_t b = 0;
    return rd(__readgsqword(0x58) + uint64_t(slot) * 8, &b, 8) ? reinterpret_cast<uint8_t*>(b) : nullptr;
}

uint64_t program_via(int slot) {
    uint8_t* blk = block_at(slot);
    uint64_t ctx = 0, vt = 0, f4 = 0;
    if (!blk || !rd(reinterpret_cast<uint64_t>(blk) + 0x1478, &ctx, 8) || !ctx || !rd(ctx, &vt, 8) || !in_game(vt) ||
        !rd(vt + 0x20, &f4, 8) || !in_game(f4))
        return 0;
    uint64_t prog = 0;
    __try {
        prog = reinterpret_cast<uint64_t (*)(uint64_t)>(f4)(ctx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    uint32_t count = 0;
    uint64_t tab = 0;
    if (!prog || !rd(prog + 0x144, &count, 4) || count == 0 || !rd(prog + 0x148, &tab, 8) || !readable(tab, 24))
        return 0;
    return prog;
}

}  // namespace

bool invoker_start(const Config& cfg) {
    g_cfg = cfg;
    HANDLE h = CreateThread(nullptr, 0, start_thread, nullptr, 0, nullptr);
    if (h) CloseHandle(h);
    return true;
}

void invoker_stop() {
    g_ready = false;
    if (!g_stoodDown.load()) {
        MH_DisableHook(MH_ALL_HOOKS);
        MH_Uninitialize();
    }
}

bool invoker_ready() { return g_ready.load() && !g_stoodDown.load() && !mod_disabled_by_fault(); }
bool invoker_stood_down() { return g_stoodDown.load() || mod_disabled_by_fault(); }
uint8_t* game_base() { return g_base; }

NativeHandler handler_of(uint64_t id) {
    auto it = g_natives.find(id);
    return it == g_natives.end() ? nullptr : reinterpret_cast<NativeHandler>(it->second);
}

bool native_exists(uint64_t id) { return g_natives.count(id) != 0; }

void native_init(uint64_t id) {
    g_id = id;
    g_argc = 0;
}

void native_push64(uint64_t cell) {
    if (g_argc < 32) g_args[g_argc++] = cell;
}

static uint32_t g_last_fault = 0;
uint32_t native_last_fault() { return g_last_fault; }

uint64_t* native_call() {
    memset(g_ret, 0, sizeof(g_ret));
    g_last_fault = kNativeSkipped;
    if (GetCurrentThreadId() != g_tickThread) return g_ret;
    if (g_stoodDown.load() || mod_disabled_by_fault()) return g_ret;
    auto it = g_natives.find(g_id);
    if (it == g_natives.end()) return g_ret;
    NativeContext ctx{g_args, g_ret, g_argc, 4};
    DWORD code = 0;
    __try {
        reinterpret_cast<NativeHandler>(it->second)(&ctx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
        memset(g_ret, 0, sizeof(g_ret));
    }
    g_last_fault = code;
    if (code) logf("native 0x%016llX faulted 0x%08X", (unsigned long long)g_id, (unsigned)code);
    return g_ret;
}

void push_entity(std::vector<uint64_t>& c, Entity e) {
    c.push_back(e.a);
    c.push_back(e.b);
}
void push_vec3(std::vector<uint64_t>& c, Vector3 v) {
    uint64_t cells[2]{};
    memcpy(cells, &v, 16);
    c.push_back(cells[0]);
    c.push_back(cells[1]);
}
void push_bool(std::vector<uint64_t>& c, bool v) { c.push_back(v ? 1 : 0); }
void push_i32(std::vector<uint64_t>& c, int32_t v) { c.push_back(static_cast<uint32_t>(v)); }
void push_u32(std::vector<uint64_t>& c, uint32_t v) { c.push_back(v); }
void push_f32(std::vector<uint64_t>& c, float v) { c.push_back(static_cast<uint64_t>(std::bit_cast<uint32_t>(v))); }
void push_ptr(std::vector<uint64_t>& c, void* p) { c.push_back(reinterpret_cast<uint64_t>(p)); }

Entity ret_entity(uint64_t* r) { return Entity{r[0], r[1]}; }
Vector3 ret_vec3(uint64_t* r) {
    Vector3 v{};
    memcpy(&v, r, 16);
    return v;
}
bool ret_bool(uint64_t* r) { return (r[0] & 0xff) != 0; }
float ret_f32(uint64_t* r) { return std::bit_cast<float>(static_cast<uint32_t>(r[0])); }
int32_t ret_i32(uint64_t* r) { return static_cast<int32_t>(r[0]); }

void register_tick(TickFn fn) { g_tick = fn; }

uint64_t script_program() {
    if (g_tls_slot >= 0)
        if (uint64_t p = program_via(g_tls_slot)) return p;
    for (int k = 0; k < 128; ++k)
        if (uint64_t p = program_via(k)) {
            if (k != g_tls_slot) logf("TLS slot %d", k);
            g_tls_slot = k;
            return p;
        }
    return 0;
}

uint8_t* game_tls_block() {
    if (g_tls_slot < 0) script_program();
    return g_tls_slot >= 0 ? block_at(g_tls_slot) : nullptr;
}

}  // namespace cp
