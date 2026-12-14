#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace cp {

enum class Species { Dog, Cat };

struct Breed {
    const char* id;
    Species species;
    uint64_t hash64;
    const char* label_en;
    const char* label_tr;
};

const std::vector<Breed>& breeds_dogs();
const std::vector<Breed>& breeds_cats();
const Breed* breed_find(const std::string& id);
const Breed& breed_default_dog();
const Breed& breed_default_cat();
const char* breed_label(const Breed& b, const std::string& lang);

}  // namespace cp
