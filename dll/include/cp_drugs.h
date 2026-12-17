#pragma once
#include <cstdint>

namespace cp {

// Drugs lying around, by the 64-bit model key: the watcher logs it when the player picks one up ("toy model=...").
struct Drug {
    uint64_t model;
    const char* name;
};
inline constexpr Drug kDrugs[] = {{0xD272163847A7E566ull, "acid"}, {0x33812FEADA58AB2Full, "cocaine"}};

}  // namespace cp
