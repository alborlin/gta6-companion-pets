// companion-pets.dll — drop-in Larp mods\ companion.
// Loads via LoadLibraryW only (no exports required). Does not replace winmm.dll.
//
// Standalone invoker: ViceHook MIT algorithm (pdata scan + PLAYER_PED_ID MinHook).
// Native ids: ScriptHook VI NativeDB (CC BY 4.0).
// DllMain/mods load pattern studied from worldsmith by worldsmithh (GPL) — no code copied.

#include "cp_i18n.h"
#include "cp_input.h"
#include "cp_invoker.h"
#include "cp_log.h"
#include "cp_menu.h"
#include "cp_overlay.h"
#include "cp_persist.h"
#include "cp_pet.h"

#include <atomic>
#include <string>
#include <windows.h>

namespace {
HMODULE g_self = nullptr;
std::atomic<bool> g_started{false};
std::wstring g_dir;
ULONGLONG g_last_save = 0;

std::wstring module_dir(HMODULE m) {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(m, path, MAX_PATH);
    std::wstring s(path);
    auto pos = s.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"." : s.substr(0, pos);
}

void on_script_tick() {
    if (!cp::invoker_ready()) return;
    cp::input_tick();
    cp::pet_tick();
    cp::menu_draw();
    auto now = GetTickCount64();
    if (cp::pet_dirty() || now - g_last_save > 30000) {
        cp::settings_save(g_dir, cp::pet_settings());
        cp::pet_dirty() = false;
        g_last_save = now;
    }
}

DWORD WINAPI bootstrap(void*) {
    g_dir = module_dir(g_self);
    cp::log_init(g_dir);
    cp::logf("companion-pets v0.1.0 (standalone C++ DLL for Larp mods\\)");
    cp::logf("dir: %ls", g_dir.c_str());

    auto settings = cp::settings_load(g_dir);
    cp::PetState st;
    cp::pet_init(st, settings);

    cp::overlay_start();
    cp::input_start();
    cp::register_tick(on_script_tick);
    cp::invoker_start();

    // Wait until invoker ready (or timeout logged inside).
    for (int i = 0; i < 6000 && !cp::invoker_ready(); i++) Sleep(100);
    if (cp::invoker_ready()) {
        cp::logf("ready");
        cp::overlay_toast(cp::tr(cp::pet_settings().lang_enum(), "mod_ready"));
    } else {
        cp::logf("invoker never became ready");
        cp::overlay_toast(cp::tr(cp::pet_settings().lang_enum(), "need_invoker"));
    }
    return 0;
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        if (g_started.exchange(true)) return TRUE;
        g_self = module;
        DisableThreadLibraryCalls(module);
        HANDLE h = CreateThread(nullptr, 0, bootstrap, nullptr, 0, nullptr);
        if (h) CloseHandle(h);
    } else if (reason == DLL_PROCESS_DETACH) {
        cp::settings_save(g_dir, cp::pet_settings());
        cp::invoker_stop();
        cp::input_stop();
        cp::overlay_stop();
    }
    return TRUE;
}
