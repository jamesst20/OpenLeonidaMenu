#pragma once
#include "ol/types.hpp"
namespace ol::detail {
struct PersonOptions {
    uint16_t unknown1; /* 1 */
    uint32_t origin;   /* 7 for scripts */
    uint16_t unknown2; /* 6 */
    uint32_t model;    /* its place in the list of models */
    float right[4];
    float forward[4];
    float up[4];
    float position[4];
    uint8_t unknown3[4];
    uint32_t outfit[3];
    uint8_t unknown4[4];
    uint8_t unknown5[4]; /* 1 */
    uint8_t unknown6;
    uint8_t unknown7[3]; /* 1 */
    uint8_t unknown8[0xc];
    uint64_t unknown9; /* 0xdffffffff */
    uint8_t unknown10[0x24];
    uint32_t unknown11; /* 16 */
    uint8_t unknown12[0x64];
    uint32_t unknown13; /* 0x1ffff */
    uint8_t unknown14[0x18];
    uint64_t unknown15; /* 0xffffffff0001ffff */
    uint8_t unknown16[0x2c];
    uint32_t unknown17[4]; /* 0x1ffff, 0, 0x1ffff, -1 */
    uint8_t unknown18[0x294];
};
struct VehicleOptions {
    uint64_t model;
    uint8_t unknown1[0x14];
    int32_t unknown2; /* -1 */
    float position[3];
    uint32_t unknown3;
    float heading;
    uint8_t unknown4[6];
    uint8_t unknown5; /* 1 */
    uint8_t unknown6[10];
    uint8_t unknown7;    /* 1 */
    bool isWholeVariant; /* the model is a variant then, for this one and the next */
    bool isVariant;
    uint8_t unknown8[12];
    float shapeDistance;
    uint8_t unknown9[4];
    int32_t detailCount;
    const uint32_t *details;
    uint8_t unknown10[0x48];
};
struct PropOptions {
    uint8_t unknown1[0x10];
    float right[4];
    float forward[4];
    float up[4];
    float position[4];
    uint8_t unknown2; /* 2 */
    uint8_t unknown3[3];
    uint32_t unknown4[3]; /* 0x3fffff, -1, 0x3fffff */
    uint64_t model;
    uint64_t unknown5; /* 0x1ffff */
    uint32_t origin;   /* 5 */
    uint32_t unknown6;
    float unknown7; /* 1 */
    uint32_t number;
    uint8_t unknown8[8];
    uint64_t unknown9[3]; /* -1, -1, 0xdffffffff */
    uint8_t unknown10;
    uint8_t unknown11[2]; /* 0x21, 8 */
    uint8_t unknown12[0x15];
    uint16_t unknown13; /* 1 */
    uint8_t unknown14[6];
    uint8_t extras[0x10];
};
enum class VehicleAnswer : int32_t { None = 0, Busy = 1, Queued = 5 };
struct PropUnusedOptions {
    uint64_t zero[16];
};
} // namespace ol::detail
