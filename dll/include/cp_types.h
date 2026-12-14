#pragma once
#include <cstdint>
#include <cstring>

#pragma pack(push, 1)
struct Entity {
    uint64_t a = 0, b = 0;
    bool valid() const { return a != 0 || b != 0; }
    bool operator==(const Entity& o) const { return a == o.a && b == o.b; }
};
using Ped = Entity;
using Vehicle = Entity;

struct Vector3 {
    float x = 0, y = 0, z = 0, _w = 0;
    static Vector3 make(float x, float y, float z) { return Vector3{x, y, z, 0}; }
};
#pragma pack(pop)

static_assert(sizeof(Entity) == 16);
static_assert(sizeof(Vector3) == 16);

struct NativeContext {
    uint64_t* args;
    uint64_t* ret;
    int32_t argc;
    int32_t retc;
};
using NativeHandler = void (*)(NativeContext*);
