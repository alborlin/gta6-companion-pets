// Standalone native invoker for Larp mods\ DLLs.
// Algorithm publicly documented by ViceHook (MIT): exception-table scan for
// handler ids, MinHook on PLAYER_PED_ID for a per-frame script tick.
// Native ids from ScriptHook VI NativeDB (CC BY 4.0).
// Load pattern studied from worldsmith by worldsmithh (GPL) — no code copied.

#include "cp_invoker.h"
#include "cp_log.h"
#include "cp_natives.h"
#include "cp_patterns.h"

#include <MinHook.h>
#include <intrin.h>
#include <psapi.h>
#include <windows.h>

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
DWORD g_tickThread = 0;
int64_t g_lastFrame = -1;
int64_t g_chosen = -1;
int64_t g_chosenSeen = 0;
int64_t g_electStart = -1;
constexpr int kElectFrames = 90;
constexpr int kLostFrames = 180;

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

IMAGE_NT_HEADERS64* nt_of(uint8_t* base) {
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    return reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
}

bool is_game_pdb_name(const char* path, size_t len) {
    constexpr char kHead[] = "game_", kTail[] = "_master.pdb";
    size_t at = len;
    while (at && path[at - 1] != '\\' && path[at - 1] != '/') at--;
    const char* name = path + at;
    size_t n = len - at, h = sizeof(kHead) - 1, t = sizeof(kTail) - 1;
    return n > h + t && _strnicmp(name, kHead, h) == 0 && _stricmp(name + n - t, kTail) == 0;
}

bool names_game_pdb(uint8_t* base) {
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
    }
    return false;
}

const wchar_t* kImagePrefixes[] = {L"victory-image-", L"darner-image-", L"larp-image-"};
bool g_mainNotGame = false;
wchar_t g_imageName[MAX_PATH] = L"";

uint8_t* find_game_image() {
    HMODULE mods[1024];
    DWORD need = 0;
    if (!EnumProcessModules(GetCurrentProcess(), mods, sizeof(mods), &need)) return nullptr;
    uint8_t* best = nullptr;
    DWORD bestSize = 0;
    auto exe = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    const DWORD count = need / static_cast<DWORD>(sizeof(HMODULE));
    const DWORD nmods = count > 1024 ? 1024 : count;
    for (DWORD i = 0; i < nmods; i++) {
        auto base = reinterpret_cast<uint8_t*>(mods[i]);
        wchar_t name[MAX_PATH];
        if (!GetModuleBaseNameW(GetCurrentProcess(), mods[i], name, MAX_PATH)) continue;
        const char* rule = names_game_pdb(base) ? "pdb" : nullptr;
        for (const wchar_t* p : kImagePrefixes)
            if (!rule && _wcsnicmp(name, p, wcslen(p)) == 0) rule = "layer-name";
        if (!rule && base == exe && !g_mainNotGame) rule = "main";
        if (!rule) continue;
        DWORD size = nt_of(base)->OptionalHeader.SizeOfImage;
        if (size > bestSize) {
            best = base;
            bestSize = size;
            wcscpy_s(g_imageName, name);
        }
    }
    return bestSize >= (64u << 20) ? best : nullptr;
}

IMAGE_SECTION_HEADER* text_of(uint8_t* base) {
    auto nt = nt_of(base);
    auto sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (memcmp(sec[i].Name, ".text", 6) == 0) return &sec[i];
    return nullptr;
}

size_t scan_natives() {
    auto nt = nt_of(g_base);
    auto& pd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    auto funcs = reinterpret_cast<RUNTIME_FUNCTION*>(g_base + pd.VirtualAddress);
    size_t count = pd.Size / sizeof(RUNTIME_FUNCTION);
    auto text = text_of(g_base);
    if (!text) return 0;
    uint32_t t0 = text->VirtualAddress, t1 = t0 + text->Misc.VirtualSize;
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
    if (g_electStart < 0) {
        g_electStart = frame;
        g_seen.clear();
    }
    auto it = std::find_if(g_seen.begin(), g_seen.end(), [&](const Seen& s) { return s.id == thread; });
    if (it == g_seen.end()) g_seen.push_back({thread, 1, frame});
    else if (it->last != frame) {
        it->frames++;
        it->last = frame;
    }
    if (frame - g_electStart < kElectFrames || g_seen.empty()) return false;
    auto best = std::max_element(g_seen.begin(), g_seen.end(), [](const Seen& x, const Seen& y) {
        return x.frames != y.frames ? x.frames < y.frames : x.id > y.id;
    });
    g_chosen = best->id;
    g_chosenSeen = frame;
    logf("elected script thread %lld", (long long)g_chosen);
    return g_chosen == thread;
}

void on_tick() {
    if (!g_frameCount || !g_thisThread) return;
    int64_t frame = call_int(g_frameCount);
    if (frame == g_lastFrame) return;
    int64_t thread = call_int(g_thisThread);
    if (thread <= 0 || !elected(frame, thread)) return;
    g_lastFrame = frame;
    g_tickThread = GetCurrentThreadId();
    if (g_tick) {
        __try {
            g_tick();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            logf("tick faulted 0x%08X", GetExceptionCode());
        }
    }
    g_tickThread = 0;
}

void hk_player_ped_id(NativeContext* ctx) {
    bool idle = false;
    if (ctx->argc >= 0 && g_ticking.compare_exchange_strong(idle, true)) {
        t_ours = true;
        on_tick();
        t_ours = false;
        g_ticking = false;
    }
    g_origPlayerPedId(ctx);
}

DWORD WINAPI start_thread(void*) {
    logf("invoker: waiting for game image");
    size_t natives = 0;
    for (int i = 0;; i++) {
        if ((g_base = find_game_image())) {
            natives = scan_natives();
            if (natives >= 1000) break;
            logf("main module has only %zu handlers; waiting for layer image", natives);
            g_mainNotGame = true;
            g_natives.clear();
            g_base = nullptr;
        }
        if (i == 6000) {
            logf("no game image after 10 minutes; staying off");
            return 0;
        }
        Sleep(100);
    }
    logf("game image %ls at %p, natives %zu", g_imageName, g_base, natives);
    patterns_resolve(g_base);

    auto ped = g_natives.find(natives::PLAYER_PED_ID);
    auto frames = g_natives.find(natives::GET_FRAME_COUNT);
    auto thread = g_natives.find(natives::GET_ID_OF_THIS_THREAD);
    if (ped == g_natives.end() || frames == g_natives.end() || thread == g_natives.end()) {
        logf("PLAYER_PED_ID / GET_FRAME_COUNT / GET_ID_OF_THIS_THREAD missing; staying off");
        return 0;
    }
    g_frameCount = reinterpret_cast<NativeHandler>(frames->second);
    g_thisThread = reinterpret_cast<NativeHandler>(thread->second);

    if (MH_Initialize() != MH_OK) {
        logf("MinHook init failed");
        return 0;
    }
    void* target = ped->second;
    if (MH_CreateHook(target, reinterpret_cast<void*>(&hk_player_ped_id), reinterpret_cast<void**>(&g_origPlayerPedId)) !=
            MH_OK ||
        MH_EnableHook(target) != MH_OK) {
        logf("hook PLAYER_PED_ID failed");
        return 0;
    }
    ped->second = reinterpret_cast<void*>(g_origPlayerPedId);
    g_ready = true;
    logf("invoker ready; tick on PLAYER_PED_ID");
    return 1;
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

bool invoker_start() {
    HANDLE h = CreateThread(nullptr, 0, start_thread, nullptr, 0, nullptr);
    if (h) CloseHandle(h);
    return true;
}

void invoker_stop() {
    g_ready = false;
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
}

bool invoker_ready() { return g_ready.load(); }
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

uint64_t* native_call() {
    memset(g_ret, 0, sizeof(g_ret));
    if (GetCurrentThreadId() != g_tickThread) return g_ret;
    auto it = g_natives.find(g_id);
    if (it == g_natives.end()) return g_ret;
    NativeContext ctx{g_args, g_ret, g_argc, 4};
    __try {
        reinterpret_cast<NativeHandler>(it->second)(&ctx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        memset(g_ret, 0, sizeof(g_ret));
        logf("native 0x%016llX faulted 0x%08X", (unsigned long long)g_id, GetExceptionCode());
    }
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
