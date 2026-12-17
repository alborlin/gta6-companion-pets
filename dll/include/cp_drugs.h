#pragma once
#include <cstdint>

namespace cp {

// Drugs lying around, by the 64-bit model key: the watcher logs it when the player picks one up ("toy model=...").
// 4622341466E1FC28 went with a crystal pickup and also lies where only weed is: a model several drugs share.
struct Drug {
    uint64_t model;
    const char* name;
};
inline constexpr Drug kDrugs[] = {{0xD272163847A7E566ull, "acid"}, {0x33812FEADA58AB2Full, "cocaine"},
                                    {0x6617D8869E9FB710ull, "weed"}, {0x4622341466E1FC28ull, "drugs"},
                                    {0x984F3DE9F93EE2CDull, "lean"}};

}  // namespace cp
