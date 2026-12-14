#pragma once
#include <cstdint>

namespace cp {

enum EnginePattern { P_PIN = 0, P_UNPIN = 1, P_COUNT = 2 };

struct PatternHit {
    void* at = nullptr;
};

void patterns_resolve(uint8_t* base);
PatternHit pattern(EnginePattern p);
bool patterns_spawn_ready();

}  // namespace cp
