// companion-pets.dll v0.1.1 — drop-in Larp mods\ companion.
// DllMain only starts a worker thread. Heavy work waits for boot + larp-image-*.
//
// Larp loads mods via LoadLibraryW *before* mapping the title as larp-image-*.dll
// (apps/larp/src/main.rs: mods::load_all then run::run). Hooking larp.exe itself
// is unsafe — we wait for the layer image and fail soft if patterns/natives miss.

#include "cp_config.h"
#include "cp_i18n.h"
#include "cp_input.h"
#include "cp_invoker.h"
#include "cp_log.h"
#include "cp_menu.h"
#include "cp_overlay.h"
#include "cp_persist.h"
#include "cp_pet.h"
#include "cp_veh.h"

#include <atomic>
#include <string>
#include <windows.h>

namespace {
HMODULE g_self = nullptr;
std::atomic<bool> g_started{false};
std::wstring g_dir;
ULONGLONG g_last_save = 0;
cp::Config g_cfg{};

std::wstring module_dir(HMODULE m) {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(m, path, MAX_PATH);
    std::wstring s(path);
    auto pos = s.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"." : s.substr(0, pos);
}

void on_script_tick_body() {
    if (!cp::invoker_ready() || cp::mod_disabled_by_fault()) return;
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

void on_script_tick() {
    DWORD code = 0;
    __try {
        on_script_tick_body();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
    }
    if (code) {
        cp::logf("script tick fault 0x%08X — disabling", code);
        cp::disable_mod_after_fault("on_script_tick");
    }
}

void init_pet_from_disk() {
    auto settings = cp::settings_load(g_dir);
    cp::PetState st;
    cp::pet_init(st, settings);
    cp::logf("settings loaded breed=%s name=%s", settings.breed_id.c_str(), settings.name.c_str());
}

int init_pet_seh() {
    DWORD code = 0;
    __try {
        init_pet_from_disk();
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
    }
    if (code) cp::logf("settings/pet_init fault 0x%08X — continuing with defaults", code);
    return 0;
}

void start_overlay_body() {
    cp::overlay_start();
    cp::input_start();
    cp::overlay_toast(cp::tr(cp::pet_settings().lang_enum(), "mod_ready"));
}

int start_overlay_seh() {
    DWORD code = 0;
    __try {
        start_overlay_body();
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
    }
    if (code) cp::logf("overlay/input fault 0x%08X — gameplay hooks still active", code);
    return 0;
}

DWORD bootstrap_body() {
    g_dir = module_dir(g_self);
    cp::log_init(g_dir);
    cp::logf("companion-pets v0.1.1");
    cp::logfw("dll dir: ", g_dir.c_str());

    g_cfg = cp::config_load(g_dir);
    cp::logf("config disable=%d safe=%d boot_delay=%us image_wait=%us", (int)g_cfg.disabled,
             (int)g_cfg.safe_mode, g_cfg.boot_delay_s, g_cfg.image_wait_s);

    if (g_cfg.disabled) {
        cp::logf("kill switch active (Disable=1 / COMPANION_PETS_DISABLE) — exiting worker");
        return 0;
    }

    cp::veh_install();
    init_pet_seh();

    cp::register_tick(on_script_tick);
    cp::invoker_start(g_cfg);

    for (int i = 0; i < 12000; i++) {
        if (cp::invoker_ready()) break;
        if (cp::invoker_stood_down() || cp::mod_disabled_by_fault()) break;
        Sleep(100);
    }

    if (cp::invoker_ready()) {
        cp::logf("ready — starting overlay");
        start_overlay_seh();
    } else {
        cp::logf("not activating overlay (invoker not ready / safe / unsupported)");
    }
    return 0;
}

DWORD WINAPI bootstrap(void*) {
    DWORD rc = 0;
    DWORD code = 0;
    __try {
        rc = bootstrap_body();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
        rc = 0;
    }
    if (code) {
        cp::logf("bootstrap top-level fault 0x%08X", code);
        cp::disable_mod_after_fault("bootstrap");
    }
    return rc;
}

void detach_cleanup() {
    if (!g_dir.empty()) cp::settings_save(g_dir, cp::pet_settings());
    cp::invoker_stop();
    cp::input_stop();
    cp::overlay_stop();
    cp::veh_remove();
}

void detach_cleanup_seh() {
    __try {
        detach_cleanup();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        if (g_started.exchange(true)) return TRUE;
        g_self = module;
        DisableThreadLibraryCalls(module);
        // Nothing else in DllMain — no hooks, no scans, no windows.
        HANDLE h = CreateThread(nullptr, 0, bootstrap, nullptr, 0, nullptr);
        if (h) CloseHandle(h);
    } else if (reason == DLL_PROCESS_DETACH) {
        detach_cleanup_seh();
    }
    return TRUE;
}
