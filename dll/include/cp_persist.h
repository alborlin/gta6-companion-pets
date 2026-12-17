#pragma once
#include "cp_breeds.h"
#include "cp_i18n.h"
#include <string>

namespace cp {

struct Settings {
    std::string lang = "tr";
    std::string breed_id;
    std::string name = "Chop";
    std::string species = "dog";
    float hunger = 80.f;
    float affection = 80.f;
    bool sniff = true;          // look for drugs while following
    bool spawn_on_boot = true;  // summon by itself once per game start
    bool invincible = true;
    bool blip = true;
    bool hud = true;
    int hud_pos = 5;       // 0 top left, 1 top centre, 2 top right, 3 bottom right, 4 bottom left, 5 beside the minimap
    std::string looks;     // "breed=1A2B3C4D;...": the look of each breed
    int seat = 0;          // where the pet rides: 0 front, 1 back, 2 truck bed
    std::string homes;     // "x,y,z;x,y,z": places where the pet roams by itself
    bool vehicle_passenger = true;
    bool attack_enabled = true;
    bool never_attack_player = true;

    Lang lang_enum() const { return lang_from(lang); }
    void set_lang(Lang l) { lang = lang_str(l); }
    Species species_enum() const {
        if (species == "cat") return Species::Cat;
        if (species == "alligator") return Species::Alligator;
        return Species::Dog;
    }
    void set_species(Species s);
};

Settings settings_load(const std::wstring& dll_dir);
void settings_save(const std::wstring& dll_dir, const Settings& s);

}  // namespace cp
