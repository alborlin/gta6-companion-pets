#include "cp_looks.h"

#include <cstring>

// The looks (outfits) that build 1.0.2.1 has for each animal model, read from the game's outfit table. They have no names.
namespace cp {
namespace {
struct Row {
    const char* breed;
    std::vector<uint32_t> looks;
};
const std::vector<Row> kRows = {
    {"crm_dog_boxer_f_00", {0x4C051B3Fu, 0x129F2FE8u}},
    {"crm_dog_boxer_m_00", {0x3D111B55u, 0x3E408F81u}},
    {"crm_dog_boxerstray_m_00", {0x11D19AC3u, 0x8E60F6E9u}},
    {"crm_dog_bulldogfrench_f_00", {0xB1B3C207u, 0xDFA3FE14u}},
    {"crm_dog_bulldogfrench_m_00", {0xFE7C209Cu, 0xC19E8010u, 0x7DD791A4u}},
    {"crm_dog_bulldogfrenchstray_m_00", {0x26FF5318u}},
    {"crm_dog_carolina_m_00", {0x904E0F50u, 0xF2CB34C0u, 0xF80D6AFAu, 0x297FC462u, 0xE0B3EBBFu}},
    {"crm_dog_carolinastray_f_00", {0xF00CAF25u}},
    {"crm_dog_carolinastray_m_00", {0x66AA1243u, 0xCBAF45E0u, 0x8B88CD3Du}},
    {"crm_dog_catahoulacur_f_00", {0xF8264FE3u, 0x40F45BC4u, 0x664DDB39u, 0x5494FC05u}},
    {"crm_dog_catahoulacur_m_00", {0x02BE1EC3u, 0x3FEEB009u, 0xF9D2ECD6u, 0xB46AEFAAu, 0x93EAF5C5u}},
    {"crm_dog_catahoulacurstray_m_00", {0x7667A6EDu, 0xEFC4DFBBu}},
    {"crm_dog_chihuahua_f_00", {0x44EF43A5u, 0xF0A595A8u}},
    {"crm_dog_chihuahua_m_00", {0xC6D2A3F7u, 0xF585BD86u}},
    {"crm_dog_chihuahuastray_m_00", {0xBBA6F40Du}},
    {"crm_dog_collieborder_f_00", {0x141E0093u, 0x3E336685u}},
    {"crm_dog_collieborder_m_00", {0xC7404B0Bu, 0x99BC6262u}},
    {"crm_dog_collieborderstray_m_00", {0x72FAAF10u}},
    {"crm_dog_foxhoundamerican_f_00", {0xDC100F1Du, 0xF3B53F16u, 0x947C7D68u}},
    {"crm_dog_foxhoundamerican_m_00", {0xA2E04EB6u, 0x7198A649u, 0xD211F31Eu}},
    {"crm_dog_malinoisbelgian_f_00", {0x473223A6u, 0x3FF26B81u}},
    {"crm_dog_malinoisbelgian_m_00", {0x08474071u, 0xDD7165D8u, 0x38B16C46u, 0xDBB9D199u, 0x1138D373u, 0x671CD661u, 0x4C8FD8C3u, 0xE0A4FCD1u}},
    {"crm_dog_maltese_f_00", {0xA5EC6AA8u, 0x55C9A12Fu}},
    {"crm_dog_maltese_m_00", {0x0C7009D0u, 0x0F716F3Eu, 0x58A378F5u}},
    {"crm_dog_pinscherdoberman_f_00", {0x4A570F27u, 0xB2FD8221u, 0xAAA89A98u, 0x6F81DD13u}},
    {"crm_dog_pinscherdoberman_m_00", {0x514E0ADDu, 0xCA4B1F96u, 0xB1DB6235u, 0xCD2F6FB6u, 0xFD16AEA1u}},
    {"crm_dog_poodlestandard_f_00", {0x27A1823Fu, 0xB8F3D115u}},
    {"crm_dog_poodlestandard_m_00", {0xFF1E0BE6u, 0x2A54C96Eu, 0xB6FED156u, 0x4554F0F8u}},
    {"crm_dog_retrieverlabrador_m_00", {0x06630342u, 0x4FCE447Cu, 0x43B1F47Du}},
    {"crm_dog_retrieverlabradorstray_f_00", {0xC02BA8B5u}},
    {"crm_dog_retrieverlabradorstray_m_00", {0x42B937CFu, 0x0D5E454Cu}},
    {"crm_dog_rottweiler_f_00", {0x03C30665u, 0x77442FB1u, 0xDC67413Au, 0xCC9C77F9u}},
    {"crm_dog_rottweiler_m_00", {0xA40B0961u, 0x84601312u, 0x854C49F8u, 0xFC07C844u, 0x24C0CE0Cu, 0x749FDC2Bu, 0x3823E543u}},
    {"crm_dog_rottweilerstray_m_00", {0x82147C1Eu, 0x0B74E73Fu}},
    {"crm_dog_shepherdaustralian_m_00", {0x883DD5DCu, 0x0977D61Eu}},
    {"crm_dog_shepherdgerman_f_00", {0x42DB4F10u, 0x01857B2Cu, 0x2940D6D6u, 0x15FFEBB6u}},
    {"crm_dog_shepherdgerman_m_00", {0x14A6042Au, 0xE09B7111u, 0x135F721Eu, 0x9EF77B9Bu, 0x2F27B50Fu, 0x12FEC974u, 0xA0F2D691u, 0xDA6BD82Fu, 0xE769ECECu, 0xFA08FA65u}},
    {"crm_dog_shepherdgermanstray_m_00", {0x8AA1D31Au, 0xF783E897u}},
    {"crm_dog_terrierbullpitamerican_f_00", {0x8B8E719Du, 0x2029955Cu, 0x52F1B906u, 0x8864C39Du}},
    {"crm_dog_terrierbullpitamerican_m_00", {0x200D4755u, 0x749CB97Du, 0xDB63BA27u, 0x437FC1EDu, 0x1894C868u, 0x1A76CE96u}},
    {"crm_dog_terrierbullpitamericanstray_m_00", {0x778A0AD8u, 0xF2D9150Fu}},
    {"crm_dog_terrieryorkshire_f_00", {0xA3AD970Bu, 0x14B5CEB2u, 0x815FF835u}},
    {"crm_dog_terrieryorkshire_m_00", {0x8FCF9290u, 0xB049AAE6u}},
    {"crm_cat_feral_m_00", {0x2C0848EBu, 0x951059D1u, 0xA21EC17Eu, 0x5D93E676u, 0x33AEEABFu}},
    {"crm_cat_shorthairamerican_m_00", {0xD34F0BABu, 0x6AA827E3u, 0x33DD49E7u, 0xB99A9BDBu, 0x779F9CECu, 0xF59EAA58u, 0x8EB3C163u, 0x5155E520u, 0x1EA9ECB8u}},
    {"crr_alligator_american_m_00", {0x51861C79u, 0xF8F22E80u, 0xC43758DBu, 0xBED15B73u, 0x43E65FD1u, 0xEB6A739Fu, 0x735F837Cu, 0xDA76AF6Fu, 0xC28DEC51u}},
    {"crr_alligator_american_m_01", {0xFAE122C9u, 0x9A509506u, 0x9CB4FB0Fu, 0x20B1FBAEu}},
    {"crr_alligator_american_m_02", {0xEF8E2795u, 0xEAD9494Cu}},
    {"crr_alligator_legendary_m_00", {0xE66DAE1Fu}},
};
}  // namespace

const std::vector<uint32_t>& looks_of(const char* breed) {
    static const std::vector<uint32_t> none;
    for (const Row& r : kRows)
        if (std::strcmp(r.breed, breed) == 0) return r.looks;
    return none;
}

}  // namespace cp
