#include "cp_config.h"
#include "cp_log.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <string>
#include <windows.h>

namespace cp {
namespace {

Config g_cfg_runtime{};

std::wstring ini_path(const std::wstring& dll_dir) { return dll_dir + L"\\companion-pets.ini"; }

bool env_truthy(const wchar_t* name) {
    wchar_t buf[32]{};
    DWORD n = GetEnvironmentVariableW(name, buf, 32);
    if (!n || n >= 32) return false;
    return buf[0] == L'1' || buf[0] == L't' || buf[0] == L'T' || buf[0] == L'y' || buf[0] == L'Y';
}

unsigned env_uint(const wchar_t* name, unsigned def) {
    wchar_t buf[32]{};
    DWORD n = GetEnvironmentVariableW(name, buf, 32);
    if (!n || n >= 32) return def;
    return static_cast<unsigned>(_wtoi(buf));
}

std::string read_ini_value(const std::wstring& path, const char* key, const char* def) {
    std::ifstream in(path);
    if (!in) return def;
    std::string line;
    std::string want = std::string(key) + "=";
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.rfind(want, 0) == 0) return line.substr(want.size());
    }
    return def;
}

bool parse_bool(const std::string& s, bool def) {
    if (s.empty()) return def;
    return s[0] == '1' || s[0] == 't' || s[0] == 'T' || s[0] == 'y' || s[0] == 'Y';
}

}  // namespace

const Config& config_get() { return g_cfg_runtime; }
void config_set_runtime(const Config& c) { g_cfg_runtime = c; }

Config config_load(const std::wstring& dll_dir) {
    Config c;
    auto path = ini_path(dll_dir);
    DWORD attr = GetFileAttributesW(path.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) {
        std::ofstream out(path);
        if (out) {
            out << "; companion-pets.ini — drop-in Larp mods\\ settings\n"
                << "; Disable=1           kill switch (load does nothing)\n"
                << "; SafeMode=1          log probes only, never hook (use on first test)\n"
                << "; BootDelay=20        seconds after attach before looking for title\n"
                << "; ImageWait=600       max seconds to wait for larp-image-* / Scarlett PDB\n"
                << "; TitleSettle=15      seconds to wait after title first appears, before scan\n"
                << "; TeleportDistance=50 warp pet behind player when farther than this (meters)\n"
                << "; WhistleVolume=50    the whistle when you call the pet to follow, 0 (none) to 100\n"
                << "; IdleBarkSeconds=30  idle barking: at most one bark this often; 0 = no limit (fights, finds and fetch always bark)\n"
                << "; SearchRadius=20     Search (Num+): look for drugs within this many meters of you\n"
                << "; RoamRadius=8        Roam (Num9): wander within this many meters of the spot\n"
                << "; RoamWait=8          Roam: seconds idling between walks\n"
                << "; ShowHud=1           mini corner HUD when menu closed (0 = hide)\n"
                << "; VehSeatOffsetX/Y/Z  hitch attach offset in vehicle-local meters (0 = auto)\n"
                << "; AttackLethal=1      extra scripted damage while attacking (only with AttackHold=0)\n"
                << "; AttackDps=45        damage per second applied in melee range\n"
                << "; AttackHold=1        police-dog hold: target kept alive until you aim at it\n"
                << "; HoldSeconds=120     hold mode: pet lets go after this long (Mouse4: let go now)\n"
                << "; AttackCharge=0      1 = charge from a distance (one lunge, then the pet stops; blocks takedowns)\n"
                << "; WatchAuto=0         1 = log a game dog's attack by itself (read-only, for mod development)\n"
                << "; HoldKillBelow=50    hold mode: a pin spares the target at this health or more, kills below it (0 = never)\n"
                << "; HoldFastPin=1       hold mode: drop the target to 45% health on contact, so the pin comes early\n"
                << "; HoldForcePin=1      hold mode: order tackles instead of waiting for the AI to pick them\n"
                << "; AutoDefend=1        go for the closest ped fighting you when the pet has no target (Num3: stay out)\n"
                << "; HoldTakedown=0      hold mode: knock the target out when reached (looks dead; experimental)\n"
                << "; OverlayWindowMatch=Americas  FG title must contain this (empty=always show)\n"
                << "Disable=0\n"
                << "SafeMode=0\n"
                << "BootDelay=20\n"
                << "ImageWait=600\n"
                << "TitleSettle=15\n"
                << "TeleportDistance=50\n"
                << "WhistleVolume=50\n"
                << "IdleBarkSeconds=30\n"
                << "SearchRadius=20\n"
                << "RoamRadius=8\n"
                << "RoamWait=8\n"
                << "ShowHud=1\n"
                << "VehSeatOffsetX=0\n"
                << "VehSeatOffsetY=0\n"
                << "VehSeatOffsetZ=0\n"
                << "AttackLethal=1\n"
                << "AttackDps=45\n"
                << "AttackHold=1\n"
                << "HoldSeconds=120\n"
                << "AttackCharge=0\n"
                << "WatchAuto=0\n"
                << "HoldKillBelow=50\n"
                << "HoldFastPin=1\n"
                << "HoldForcePin=1\n"
                << "AutoDefend=1\n"
                << "HoldTakedown=0\n"
                << "OverlayWindowMatch=Americas\n";
        }
    }

    c.disabled = parse_bool(read_ini_value(path, "Disable", "0"), false);
    c.safe_mode = parse_bool(read_ini_value(path, "SafeMode", "0"), false);
    c.boot_delay_s = static_cast<unsigned>(atoi(read_ini_value(path, "BootDelay", "20").c_str()));
    c.image_wait_s = static_cast<unsigned>(atoi(read_ini_value(path, "ImageWait", "600").c_str()));
    c.title_settle_s = static_cast<unsigned>(atoi(read_ini_value(path, "TitleSettle", "15").c_str()));
    c.teleport_distance = static_cast<float>(atof(read_ini_value(path, "TeleportDistance", "50").c_str()));
    c.roam_radius = static_cast<float>(atof(read_ini_value(path, "RoamRadius", "8").c_str()));
    c.roam_wait_s = static_cast<float>(atof(read_ini_value(path, "RoamWait", "8").c_str()));
    c.show_hud = parse_bool(read_ini_value(path, "ShowHud", "1"), true);
    c.veh_seat_offset_x = static_cast<float>(atof(read_ini_value(path, "VehSeatOffsetX", "0").c_str()));
    c.veh_seat_offset_y = static_cast<float>(atof(read_ini_value(path, "VehSeatOffsetY", "0").c_str()));
    c.veh_seat_offset_z = static_cast<float>(atof(read_ini_value(path, "VehSeatOffsetZ", "0").c_str()));
    c.attack_lethal = parse_bool(read_ini_value(path, "AttackLethal", "1"), true);
    c.attack_dps = static_cast<float>(atof(read_ini_value(path, "AttackDps", "45").c_str()));
    c.attack_hold = parse_bool(read_ini_value(path, "AttackHold", "1"), true);
    c.attack_charge = parse_bool(read_ini_value(path, "AttackCharge", "0"), false);
    c.watch_auto = parse_bool(read_ini_value(path, "WatchAuto", "0"), false);
    c.hold_kill_below = atoi(read_ini_value(path, "HoldKillBelow", "50").c_str());
    if (c.hold_kill_below < 0) c.hold_kill_below = 0;
    if (c.hold_kill_below > 1000) c.hold_kill_below = 1000;
    c.hold_fast_pin = parse_bool(read_ini_value(path, "HoldFastPin", "1"), true);
    c.hold_force_pin = parse_bool(read_ini_value(path, "HoldForcePin", "1"), true);
    c.auto_defend = parse_bool(read_ini_value(path, "AutoDefend", "1"), true);
    c.hold_takedown = parse_bool(read_ini_value(path, "HoldTakedown", "0"), false);
    c.hold_seconds = static_cast<float>(atof(read_ini_value(path, "HoldSeconds", "120").c_str()));

    if (env_truthy(L"COMPANION_PETS_DISABLE")) c.disabled = true;
    if (env_truthy(L"COMPANION_PETS_SAFE")) c.safe_mode = true;
    c.boot_delay_s = env_uint(L"COMPANION_PETS_BOOT_DELAY", c.boot_delay_s);

    if (c.boot_delay_s > 600) c.boot_delay_s = 600;
    if (c.image_wait_s < 30) c.image_wait_s = 30;
    if (c.title_settle_s > 300) c.title_settle_s = 300;
    if (c.teleport_distance < 10.f) c.teleport_distance = 10.f;
    if (c.teleport_distance > 500.f) c.teleport_distance = 500.f;
    c.whistle_volume = std::clamp(atoi(read_ini_value(path, "WhistleVolume", "50").c_str()), 0, 100);
    c.idle_bark_s = std::clamp(atoi(read_ini_value(path, "IdleBarkSeconds", "30").c_str()), 0, 3600);
    c.search_radius = static_cast<float>(atof(read_ini_value(path, "SearchRadius", "20").c_str()));
    if (!(c.search_radius >= 5.f)) c.search_radius = 5.f;  // also catches NaN
    if (c.search_radius > 60.f) c.search_radius = 60.f;
    if (!(c.roam_radius >= 2.f)) c.roam_radius = 2.f;  // also catches NaN
    if (c.roam_radius > 60.f) c.roam_radius = 60.f;
    if (!(c.roam_wait_s >= 0.f)) c.roam_wait_s = 0.f;
    if (c.roam_wait_s > 120.f) c.roam_wait_s = 120.f;
    if (c.attack_dps < 5.f) c.attack_dps = 5.f;
    if (c.attack_dps > 500.f) c.attack_dps = 500.f;
    if (!(c.hold_seconds >= 10.f)) c.hold_seconds = 10.f;  // also catches NaN
    if (c.hold_seconds > 600.f) c.hold_seconds = 600.f;
    c.overlay_window_match = read_ini_value(path, "OverlayWindowMatch", "Americas");
    // Trim spaces
    while (!c.overlay_window_match.empty() &&
           (c.overlay_window_match.back() == ' ' || c.overlay_window_match.back() == '\r'))
        c.overlay_window_match.pop_back();
    size_t start = 0;
    while (start < c.overlay_window_match.size() && c.overlay_window_match[start] == ' ') start++;
    if (start) c.overlay_window_match = c.overlay_window_match.substr(start);

    g_cfg_runtime = c;
    logf("config: OverlayWindowMatch=\"%s\"", c.overlay_window_match.c_str());
    return c;
}

}  // namespace cp
