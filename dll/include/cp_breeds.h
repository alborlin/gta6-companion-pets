#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace cp {

enum class Species { Dog, Cat };
enum class PetSize { Small, Large };  // Small = carriable

struct Breed {
    const char* id;
    Species species;
    uint64_t hash64;
    const char* label_en;
    const char* label_tr;
    PetSize size = PetSize::Large;
};

const std::vector<Breed>& breeds_dogs();
const std::vector<Breed>& breeds_cats();
const Breed* breed_find(const std::string& id);
const Breed& breed_default_dog();
const Breed& breed_default_cat();
const char* breed_label(const Breed& b, const std::string& lang);

// Runtime: IS_MODEL_VALID / IS_MODEL_IN_CDIMAGE — hide broken catalog entries from the menu.
bool breed_model_available(const Breed& b);
// Call once from the script tick after PLAYER_PED_ID returns a valid ped (and game HWND exists).
// Do not call from the bootstrap worker — off-tick natives no-op and would hide every breed.
void breeds_refresh_validity();
size_t breeds_count_available(Species sp);
bool breed_next_available(Species sp, size_t* idx, int dir);  // advances *idx to next available

}  // namespace cp
