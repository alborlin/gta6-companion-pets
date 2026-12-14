#include "cp_breeds.h"
#include "cp_log.h"
#include "cp_natives.h"

#include <algorithm>
#include <iterator>
#include <vector>
#include <windows.h>

namespace cp {
namespace {

const Breed kDogs[] = {
    {"crm_dog_boxer_f_00", Species::Dog, 0x696AD784718503C1ull, "Boxer", "Boxer"},
    {"crm_dog_boxer_m_00", Species::Dog, 0xDD858E36C43748F1ull, "Boxer", "Boxer"},
    {"crm_dog_boxerstray_m_00", Species::Dog, 0x9957513219147E9Cull, "Boxer (stray)", "Sokak Boxer"},
    {"crm_dog_bulldogfrench_f_00", Species::Dog, 0x524F727E17D9E3DAull, "French Bulldog", "Fransız Bulldog"},
    {"crm_dog_bulldogfrench_m_00", Species::Dog, 0xC968E5447A26CB76ull, "French Bulldog", "Fransız Bulldog"},
    {"crm_dog_bulldogfrenchstray_m_00", Species::Dog, 0xBF0968D0E726B44Cull, "French Bulldog (stray)",
     "Sokak Fransız Bulldog"},
    {"crm_dog_carolina_m_00", Species::Dog, 0xED4418E4994E2A59ull, "Carolina Dog", "Carolina Köpeği"},
    {"crm_dog_carolinastray_f_00", Species::Dog, 0xF32D888726E0B25Eull, "Carolina Dog (stray)", "Sokak Carolina"},
    {"crm_dog_carolinastray_m_00", Species::Dog, 0x567E5686EE64E605ull, "Carolina Dog (stray)", "Sokak Carolina"},
    {"crm_dog_catahoulacur_f_00", Species::Dog, 0x69B3CE595C36A94Full, "Catahoula Cur", "Catahoula Cur"},
    {"crm_dog_catahoulacur_m_00", Species::Dog, 0x757D29DD008C9A10ull, "Catahoula Cur", "Catahoula Cur"},
    {"crm_dog_catahoulacurstray_m_00", Species::Dog, 0xA90728165725A86Dull, "Catahoula Cur (stray)", "Sokak Catahoula"},
    {"crm_dog_chihuahua_f_00", Species::Dog, 0x1FC105F712AC5FFEull, "Chihuahua", "Chihuahua", PetSize::Small},
    {"crm_dog_chihuahua_m_00", Species::Dog, 0x4CEF56F74A60D46Aull, "Chihuahua", "Chihuahua", PetSize::Small},
    {"crm_dog_chihuahuastray_m_00", Species::Dog, 0xD0D9D90B4952D157ull, "Chihuahua (stray)", "Sokak Chihuahua",
     PetSize::Small},
    {"crm_dog_collieborder_f_00", Species::Dog, 0x4FE7CCDEF490A242ull, "Border Collie", "Border Collie"},
    {"crm_dog_collieborder_m_00", Species::Dog, 0xDBBA7C3D07B76953ull, "Border Collie", "Border Collie"},
    {"crm_dog_collieborderstray_m_00", Species::Dog, 0x3F6AC9CC05284F83ull, "Border Collie (stray)",
     "Sokak Border Collie"},
    {"crm_dog_foxhoundamerican_f_00", Species::Dog, 0x530119CE2C8C2C7Bull, "American Foxhound", "Amerikan Foxhound"},
    {"crm_dog_foxhoundamerican_m_00", Species::Dog, 0xF214BEDDCCA5D317ull, "American Foxhound", "Amerikan Foxhound"},
    {"crm_dog_malinoisbelgian_f_00", Species::Dog, 0xF3928FEB8B3A9E6Aull, "Belgian Malinois", "Belçika Malinois"},
    {"crm_dog_malinoisbelgian_m_00", Species::Dog, 0x9358E3A84ADD3C63ull, "Belgian Malinois", "Belçika Malinois"},
    {"crm_dog_maltese_f_00", Species::Dog, 0x28AA5A0B4023564Aull, "Maltese", "Maltese", PetSize::Small},
    {"crm_dog_maltese_m_00", Species::Dog, 0xEB46F3055CFCD3B6ull, "Maltese", "Maltese", PetSize::Small},
    {"crm_dog_pinscherdoberman_f_00", Species::Dog, 0x0D218D6D1BC9A48Eull, "Doberman Pinscher", "Doberman"},
    {"crm_dog_pinscherdoberman_m_00", Species::Dog, 0x72FA12A8666EFEF6ull, "Doberman Pinscher", "Doberman"},
    {"crm_dog_poodlestandard_f_00", Species::Dog, 0xA09E694941B76EC4ull, "Standard Poodle", "Standart Poodle"},
    {"crm_dog_poodlestandard_m_00", Species::Dog, 0x86F582C846A9860Eull, "Standard Poodle", "Standart Poodle"},
    {"crm_dog_retrieverlabrador_m_00", Species::Dog, 0x90672F82474E460Full, "Labrador Retriever", "Labrador"},
    {"crm_dog_retrieverlabradorstray_f_00", Species::Dog, 0xAC8542F2AC438A96ull, "Labrador Retriever (stray)",
     "Sokak Labrador"},
    {"crm_dog_retrieverlabradorstray_m_00", Species::Dog, 0xC9B1F3598F911CB1ull, "Labrador Retriever (stray)",
     "Sokak Labrador"},
    {"crm_dog_rottweiler_f_00", Species::Dog, 0x3B7318464FD78059ull, "Rottweiler", "Rottweiler"},
    {"crm_dog_rottweiler_m_00", Species::Dog, 0x3CD15BC7AE86F886ull, "Rottweiler", "Rottweiler"},
    {"crm_dog_rottweilerstray_m_00", Species::Dog, 0xD067B5F0EDEAFCCFull, "Rottweiler (stray)", "Sokak Rottweiler"},
    {"crm_dog_shepherdaustralian_m_00", Species::Dog, 0x7B17DF6E9F694C8Full, "Australian Shepherd",
     "Avustralya Çoban Köpeği"},
    {"crm_dog_shepherdgerman_f_00", Species::Dog, 0xCBA22053E601503Aull, "German Shepherd", "Alman Kurdu"},
    {"crm_dog_shepherdgerman_m_00", Species::Dog, 0x1CFE14F55D98CE23ull, "German Shepherd", "Alman Kurdu"},
    {"crm_dog_shepherdgermanstray_m_00", Species::Dog, 0xA4042CEBCB47589Eull, "German Shepherd (stray)",
     "Sokak Alman Kurdu"},
    {"crm_dog_terrierbullpitamerican_f_00", Species::Dog, 0x21C22A21438D2714ull, "American Pit Bull Terrier",
     "Amerikan Pitbull"},
    {"crm_dog_terrierbullpitamerican_m_00", Species::Dog, 0x93E7B25792C942F7ull, "American Pit Bull Terrier",
     "Amerikan Pitbull"},
    {"crm_dog_terrierbullpitamericanstray_m_00", Species::Dog, 0xE502DFE97EC6494Eull,
     "American Pit Bull Terrier (stray)", "Sokak Pitbull"},
    {"crm_dog_terrieryorkshire_f_00", Species::Dog, 0x8948195E4814E12Eull, "Yorkshire Terrier", "Yorkshire Terrier",
     PetSize::Small},
    {"crm_dog_terrieryorkshire_m_00", Species::Dog, 0xA4BC403328D25299ull, "Yorkshire Terrier", "Yorkshire Terrier",
     PetSize::Small},
};

const Breed kCats[] = {
    {"crm_cat_feral_m_00", Species::Cat, 0x9F0F8BC9AA7474B5ull, "Feral Cat", "Sokak Kedisi", PetSize::Small},
    {"crm_cat_shorthairamerican_m_00", Species::Cat, 0xE69175F200B551C1ull, "American Shorthair", "Amerikan Shorthair",
     PetSize::Small},
    {"crm_cat_domestic_m_00", Species::Cat, 0x4E96EEC008E84A97ull, "Domestic Cat", "Ev Kedisi", PetSize::Small},
};

// Scarlett animal ped keys (models.tsv / RESEARCH). Large — no special vehicle seating.
const Breed kAlligators[] = {
    {"a_c_alligator_01", Species::Alligator, 0xE16499EB1B7A6734ull, "Alligator", "Timsah"},
    {"crr_alligator_american_m_00", Species::Alligator, 0xD824844D21A18524ull, "American Alligator",
     "Amerikan Timsahı"},
    {"crr_alligator_american_m_01", Species::Alligator, 0x2BAC3FDB15AB81A9ull, "American Alligator",
     "Amerikan Timsahı"},
    {"crr_alligator_american_m_02", Species::Alligator, 0xCC163C23E5B4C53Aull, "American Alligator",
     "Amerikan Timsahı"},
    {"crr_alligator_legendary_m_00", Species::Alligator, 0x3B07B997653A57C7ull, "Legendary Alligator",
     "Efsanevi Timsah"},
};

std::vector<uint8_t> g_dog_ok;
std::vector<uint8_t> g_cat_ok;
std::vector<uint8_t> g_alligator_ok;
bool g_validity_ready = false;

const std::vector<Breed>& list_for(Species sp) { return breeds_for(sp); }
std::vector<uint8_t>& ok_for(Species sp) {
    if (sp == Species::Cat) return g_cat_ok;
    if (sp == Species::Alligator) return g_alligator_ok;
    return g_dog_ok;
}

void refresh_one(Species sp) {
    auto& list = list_for(sp);
    auto& ok = ok_for(sp);
    ok.assign(list.size(), 1);
    int bad = 0;
    for (size_t i = 0; i < list.size(); i++) {
        bool valid = false, in_cd = false;
        __try {
            valid = natives::is_model_valid(list[i].hash64);
            in_cd = natives::is_model_in_cdimage(list[i].hash64);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            valid = in_cd = false;
        }
        ok[i] = (valid || in_cd) ? 1 : 0;
        if (!ok[i]) {
            bad++;
            logf("breed hide: %s model=0x%016llX VALID=%d CDIMAGE=%d", list[i].id,
                 (unsigned long long)list[i].hash64, (int)valid, (int)in_cd);
        }
    }
    logf("breed validity %s: %zu ok, %d hidden", species_key(sp), list.size() - (size_t)bad, bad);
}

}  // namespace

const std::vector<Breed>& breeds_dogs() {
    static std::vector<Breed> v(std::begin(kDogs), std::end(kDogs));
    return v;
}
const std::vector<Breed>& breeds_cats() {
    static std::vector<Breed> v(std::begin(kCats), std::end(kCats));
    return v;
}
const std::vector<Breed>& breeds_alligators() {
    static std::vector<Breed> v(std::begin(kAlligators), std::end(kAlligators));
    return v;
}
const std::vector<Breed>& breeds_for(Species sp) {
    if (sp == Species::Cat) return breeds_cats();
    if (sp == Species::Alligator) return breeds_alligators();
    return breeds_dogs();
}
const char* species_key(Species sp) {
    if (sp == Species::Cat) return "cat";
    if (sp == Species::Alligator) return "alligator";
    return "dog";
}
const Breed* breed_find(const std::string& id) {
    for (auto& b : breeds_dogs())
        if (id == b.id) return &b;
    for (auto& b : breeds_cats())
        if (id == b.id) return &b;
    for (auto& b : breeds_alligators())
        if (id == b.id) return &b;
    return nullptr;
}
const Breed& breed_default_dog() { return breeds_dogs()[36]; }
const Breed& breed_default_cat() { return breeds_cats()[1]; }
const Breed& breed_default_alligator() { return breeds_alligators()[0]; }
const char* breed_label(const Breed& b, const std::string& lang) {
    return lang == "tr" ? b.label_tr : b.label_en;
}

bool breed_model_available(const Breed& b) {
    auto& list = list_for(b.species);
    auto& ok = ok_for(b.species);
    for (size_t i = 0; i < list.size(); i++) {
        if (list[i].id != b.id) continue;
        if (!g_validity_ready || i >= ok.size()) return true;
        return ok[i] != 0;
    }
    return false;
}

void breeds_refresh_validity() {
    refresh_one(Species::Dog);
    refresh_one(Species::Cat);
    refresh_one(Species::Alligator);
    g_validity_ready = true;
}

size_t breeds_count_available(Species sp) {
    auto& list = list_for(sp);
    if (!g_validity_ready) return list.size();
    auto& ok = ok_for(sp);
    size_t n = 0;
    for (size_t i = 0; i < list.size() && i < ok.size(); i++)
        if (ok[i]) n++;
    return n;
}

bool breed_next_available(Species sp, size_t* idx, int dir) {
    auto& list = list_for(sp);
    if (!idx || list.empty()) return false;
    int n = (int)list.size();
    int cur = (int)(*idx % (size_t)n);
    int step_dir = dir == 0 ? 1 : (dir > 0 ? 1 : -1);
    int start = dir == 0 ? cur : ((cur + step_dir) % n + n) % n;
    for (int k = 0; k < n; k++) {
        int i = ((start + k * step_dir) % n + n) % n;
        if (!g_validity_ready || ok_for(sp)[(size_t)i]) {
            *idx = (size_t)i;
            return true;
        }
    }
    return false;
}

}  // namespace cp
