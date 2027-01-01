#pragma once

#include "ol/ol.hpp"

/* What the game has about the gears of a vehicle. The first ones drive backwards. */
struct GearboxData {
    uint8_t unknown1[8];
    uintptr_t owner;     /* the vehicle, or 0 for a free entry; the game keeps flags in its lowest bits */
    uint8_t unknown2[8]; /* the vehicle again, which stays there when the entry is free */
    uintptr_t handling;  /* the part with the gears */
    uint8_t unknown3[0x48];
    float clutch; /* 1 when it holds, 0 when it is open */
    uint8_t unknown4[0x28];
    float ratio; /* below 0 for backwards */
    uint8_t unknown5[0x3c];
    int32_t gear;
    uint8_t unknown6[4];
    int32_t wanted; /* what it changes to, which the game keeps between the lowest and the highest */
    uint8_t unknown7[4];
    int32_t gears; /* with those for backwards */
    int32_t highest;
    int32_t lowest;
    uint8_t unknown8[8];
    int32_t firstForwards;
    uint8_t unknown9[0xc];
};
static_assert(offsetof(GearboxData, owner) == 0x8 && offsetof(GearboxData, clutch) == 0x68 &&
                  offsetof(GearboxData, ratio) == 0x94 && offsetof(GearboxData, gear) == 0xd4 &&
                  offsetof(GearboxData, wanted) == 0xdc && offsetof(GearboxData, gears) == 0xe4 &&
                  offsetof(GearboxData, highest) == 0xe8 && offsetof(GearboxData, lowest) == 0xec &&
                  offsetof(GearboxData, firstForwards) == 0xf8 && sizeof(GearboxData) == 0x108,
              "gearboxes must match the game");

/* Also true when the game's list does not have the model. */
bool isForRoads(const ol::Vehicle &vehicle);

/* That of a vehicle for roads, when what the game has fits together. */
struct Gearbox {
    uintptr_t place = 0; /* of the data in the game, or 0 without one */
    bool isElectric = false;
    GearboxData data = {};

    static Gearbox of(const ol::Vehicle &vehicle);

    /* Where the game keeps the one of the vehicle with this object, or 0. */
    static uintptr_t placeOf(uintptr_t object);

    explicit operator bool() const { return place != 0; }

    [[nodiscard]] bool isBackwards() const { return data.gear < data.firstForwards; }

    /* How many times faster the engine turns in the one gear than in the other, or 0. */
    [[nodiscard]] float between(int32_t gear, int32_t other) const;
};

inline constexpr auto gearboxNeeds = ol::listOf<menu::addresses::gearboxList, menu::addresses::handlingGears>;
