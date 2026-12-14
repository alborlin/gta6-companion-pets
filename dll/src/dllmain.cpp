// companion-pets.dll v1.0.4-test10 — worker body (started from dll_entry.c DllMain).
//
// Larp-Ayran facts (apps/larp/src):
// - main.rs: host renamed to victory.exe, then mods::load_all on MAIN thread
//   before run::run — at attach time the Scarlett title is not mapped.
// - mods.rs: plain LoadLibraryW, no init export; scans <root>\mods, <bin>\mods,
//   %LOCALAPPDATA%\larp\mods (.dll/.asi). LARP_NO_MODS=1 skips.
// Title is Xbox Series (Scarlett) game_scarlett_master, mapped later as
// larp-image-*.dll (or victory-/darner-image-*). Retail-PC byte patterns may miss.

#include "cp_breeds.h"
#include "cp_config.h"
#include "cp_i18n.h"
#include "cp_version.h"
#include "cp_input.h"
#include "cp_invoker.h"
#include "cp_log.h"
#include "cp_menu.h"
#include "cp_natives.h"
#include "cp_overlay.h"
#include "cp_persist.h"
#include "cp_pet.h"
#include "cp_veh.h"
#include "cp_watchdog.h"

#include <atomic>
#include <string>
#include <windows.h>

namespace {
HMODULE g_self = nullptr;
std::atomic<bool> g_started{false};
std::wstring g_dir;
ULONGLONG g_last_save = 0;
cp::Config g_cfg{};

// World-ready gate: valid player ped + real game HWND for several consecutive ticks
// before breed validation (avoids permanently hiding all breeds on early off-tick checks).
constexpr int kWorldReadyTicks = 8;
int g_world_ready_streak = 0;
bool g_breeds_validated = false;
bool g_world_announced = false;

std::wstring module_dir(HMODULE m) {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(m, path, MAX_PATH);
    std::wstring s(path);
    auto pos = s.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"." : s.substr(0, pos);
}

int refresh_breeds_seh() {
    DWORD code = 0;
    __try {
        cp::breeds_refresh_validity();
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
    }
    if (code) cp::logf("breed validity refresh fault 0x%08X", code);
    return 0;
}

bool player_ped_valid_seh() {
    DWORD code = 0;
    int ok = 0;
    __try {
        auto ped = cp::natives::player_ped();
        ok = (ped.valid() && cp::natives::does_exist(ped)) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
        ok = 0;
    }
    (void)code;
    return ok != 0;
}

void maybe_validate_breeds() {
    if (g_breeds_validated) return;
    bool ped_ok = player_ped_valid_seh();
    bool win_ok = cp::overlay_game_ready();
    if (ped_ok && win_ok) {
        if (++g_world_ready_streak >= kWorldReadyTicks) {
            cp::logf("world ready (ped+game HWND for %d ticks) — validating breeds",
                     kWorldReadyTicks);
            if (refresh_breeds_seh() &&
                !cp::breed_model_available(cp::pet_breed(cp::pet_state(), cp::pet_settings()))) {
                cp::pet_cycle_breed(cp::pet_state(), cp::pet_settings(), 1);
                cp::pet_dirty() = true;
            }
            // Fetch prop/weapon probes are lazy + spread across ticks (first give / background).
            // Do not run 26 IS_MODEL_* checks in this tick.
            g_breeds_validated = true;
        }
    } else {
        g_world_ready_streak = 0;
    }
}

void on_script_tick_body() {
    if (!cp::invoker_ready() || cp::mod_disabled_by_fault()) return;
    cp::watchdog_beat_script();

    // Fast path: keep breed/window gating cheap; never wait on the overlay thread.
    maybe_validate_breeds();

    // Hotkeys / menu / pet still run; input itself gates on foreground game HWND.
    cp::input_tick();
    cp::pet_tick();
    cp::menu_draw();
    auto now = GetTickCount64();
    if (cp::pet_dirty() || now - g_last_save > 30000) {
        cp::settings_save(g_dir, cp::pet_settings());
        cp::pet_dirty() = false;
        g_last_save = now;
    }

    if (!g_world_announced && g_breeds_validated && cp::overlay_game_ready()) {
        g_world_announced = true;
        cp::logf("world online — breeds validated, game HWND ready");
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
    cp::pet_set_data_dir(g_dir);
    auto settings = cp::settings_load(g_dir);
    cp::PetState st;
    // Applies saved lang (and the rest) before overlay/menu/HUD first draw.
    cp::pet_init(st, settings);
    cp::logf("settings loaded lang=%s breed=%s name=%s species=%s", settings.lang.c_str(),
             settings.breed_id.c_str(), settings.name.c_str(), settings.species.c_str());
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
    // Yield so LoadLibraryW / mods::load_all can finish and drop the host rename
    // before we touch files or EnumProcessModules heavily.
    Sleep(100);

    g_dir = module_dir(g_self);
    cp::log_init(g_dir);
    cp::log_install_crash_handlers();
    cp::watchdog_start();
    cp::logi("companion-pets v" CP_VERSION_STRING);
    cp::logfw("dll dir: ", g_dir.c_str());
    cp::logi("note: DllMain was CreateThread-only; title (Scarlett) not present at attach");

    g_cfg = cp::config_load(g_dir);
    cp::logf("config disable=%d safe=%d boot_delay=%us image_wait=%us title_settle=%us teleport=%.1f show_hud=%d",
             (int)g_cfg.disabled, (int)g_cfg.safe_mode, g_cfg.boot_delay_s, g_cfg.image_wait_s,
             g_cfg.title_settle_s, g_cfg.teleport_distance, (int)g_cfg.show_hud);
    // Runtime config first (ShowHud etc.); full HUD sync after pets.json load in pet_init.
    cp::config_set_runtime(g_cfg);

    if (g_cfg.disabled) {
        cp::logf("kill switch active (Disable=1 / COMPANION_PETS_DISABLE) — exiting worker");
        return 0;
    }

    cp::veh_install();
    init_pet_seh();
    cp::pet_apply_config(g_cfg);  // after settings load so ShowHud + settings.hud AND correctly

    cp::register_tick(on_script_tick);
    cp::invoker_start(g_cfg);

    for (int i = 0; i < 12000; i++) {
        if (cp::invoker_ready()) break;
        if (cp::invoker_stood_down() || cp::mod_disabled_by_fault()) break;
        Sleep(100);
    }

    if (cp::invoker_ready()) {
        // Breed validation is deferred to the script tick once PLAYER_PED_ID returns a
        // valid ped and the real game HWND exists (bootstrap natives are off-tick no-ops).
        cp::logf("ready — starting overlay; breed validation deferred until world+HWND ready");
        start_overlay_seh();
    } else {
        cp::logf("not activating overlay (invoker not ready / safe / unsupported)");
    }
    return 0;
}

}  // namespace

extern "C" DWORD WINAPI cp_bootstrap(void* module) {
    if (g_started.exchange(true)) return 0;
    g_self = static_cast<HMODULE>(module);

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
