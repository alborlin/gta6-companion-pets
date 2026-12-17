#include "cp_persist.h"
#include <cstdlib>
#include "cp_log.h"

#include <fstream>
#include <sstream>
#include <windows.h>

namespace cp {
namespace {

std::wstring data_dir(const std::wstring& dll_dir) { return dll_dir + L"\\companion-pets"; }
std::wstring pets_path(const std::wstring& dll_dir) { return data_dir(dll_dir) + L"\\pets.json"; }

// Minimal JSON without a dependency (settings only).
std::string get_str(const std::string& json, const char* key, const std::string& def) {
    std::string pat = std::string("\"") + key + "\"";
    auto p = json.find(pat);
    if (p == std::string::npos) return def;
    p = json.find(':', p);
    if (p == std::string::npos) return def;
    p = json.find('"', p);
    if (p == std::string::npos) return def;
    auto q = json.find('"', p + 1);
    if (q == std::string::npos) return def;
    return json.substr(p + 1, q - p - 1);
}

float get_num(const std::string& json, const char* key, float def) {
    std::string pat = std::string("\"") + key + "\"";
    auto p = json.find(pat);
    if (p == std::string::npos) return def;
    p = json.find(':', p);
    if (p == std::string::npos) return def;
    return static_cast<float>(atof(json.c_str() + p + 1));
}

bool get_bool(const std::string& json, const char* key, bool def) {
    std::string pat = std::string("\"") + key + "\"";
    auto p = json.find(pat);
    if (p == std::string::npos) return def;
    p = json.find(':', p);
    if (p == std::string::npos) return def;
    auto t = json.find("true", p);
    auto f = json.find("false", p);
    if (t != std::string::npos && (f == std::string::npos || t < f)) return true;
    if (f != std::string::npos) return false;
    return def;
}

}  // namespace

void Settings::set_species(Species s) {
    species = species_key(s);
    if (s == Species::Cat) breed_id = breed_default_cat().id;
    else if (s == Species::Alligator) breed_id = breed_default_alligator().id;
    else breed_id = breed_default_dog().id;
}

Settings settings_load(const std::wstring& dll_dir) {
    Settings s;
    s.breed_id = breed_default_dog().id;
    std::ifstream in(pets_path(dll_dir));
    if (!in) return s;
    std::stringstream ss;
    ss << in.rdbuf();
    auto json = ss.str();
    s.lang = get_str(json, "lang", s.lang);
    s.breed_id = get_str(json, "breed_id", s.breed_id);
    s.name = get_str(json, "name", s.name);
    s.species = get_str(json, "species", s.species);
    s.hunger = get_num(json, "hunger", s.hunger);
    s.affection = get_num(json, "affection", s.affection);
    s.sniff = get_bool(json, "sniff", s.sniff);
    s.spawn_on_boot = get_bool(json, "spawn_on_boot", s.spawn_on_boot);
    s.invincible = get_bool(json, "invincible", s.invincible);
    s.blip = get_bool(json, "blip", s.blip);
    s.hud = get_bool(json, "hud", s.hud);
    s.hud_pos = static_cast<int>(get_num(json, "hud_pos", static_cast<float>(s.hud_pos)));
    if (s.hud_pos < 0 || s.hud_pos > 5) s.hud_pos = 5;
    s.homes = get_str(json, "homes", s.homes);
    s.seat = static_cast<int>(get_num(json, "seat", 0.f));
    s.looks = get_str(json, "looks", s.looks);
    if (s.seat < 0 || s.seat > 2) s.seat = 0;
    s.vehicle_passenger = get_bool(json, "vehicle_passenger", s.vehicle_passenger);
    s.attack_enabled = get_bool(json, "attack_enabled", s.attack_enabled);
    s.never_attack_player = get_bool(json, "never_attack_player", s.never_attack_player);
    return s;
}

void settings_save(const std::wstring& dll_dir, const Settings& s) {
    CreateDirectoryW(data_dir(dll_dir).c_str(), nullptr);
    std::ofstream out(pets_path(dll_dir));
    if (!out) {
        logf("persist: cannot write pets.json");
        return;
    }
    out << "{\n"
        << "  \"lang\": \"" << s.lang << "\",\n"
        << "  \"breed_id\": \"" << s.breed_id << "\",\n"
        << "  \"name\": \"" << s.name << "\",\n"
        << "  \"species\": \"" << s.species << "\",\n"
        << "  \"hunger\": " << s.hunger << ",\n"
        << "  \"affection\": " << s.affection << ",\n"
        << "  \"sniff\": " << (s.sniff ? "true" : "false") << ",\n"
        << "  \"spawn_on_boot\": " << (s.spawn_on_boot ? "true" : "false") << ",\n"
        << "  \"invincible\": " << (s.invincible ? "true" : "false") << ",\n"
        << "  \"blip\": " << (s.blip ? "true" : "false") << ",\n"
        << "  \"hud\": " << (s.hud ? "true" : "false") << ",\n"
        << "  \"hud_pos\": " << s.hud_pos << ",\n"
        << "  \"looks\": \"" << s.looks << "\",\n"
        << "  \"seat\": " << s.seat << ",\n"
        << "  \"homes\": \"" << s.homes << "\",\n"
        << "  \"vehicle_passenger\": " << (s.vehicle_passenger ? "true" : "false") << ",\n"
        << "  \"attack_enabled\": " << (s.attack_enabled ? "true" : "false") << ",\n"
        << "  \"never_attack_player\": " << (s.never_attack_player ? "true" : "false") << "\n"
        << "}\n";
}

}  // namespace cp
