#pragma once

#include "ol/ol.hpp"

/* What a vehicle can tow with. The addresses are 0 for what it does not have. */
struct TowGear {
    uintptr_t hitch = 0; /* for a trailer */
    uintptr_t hook = 0;  /* of a tow truck or a helicopter */

    static TowGear of(const ol::Entity &vehicle);

    friend constexpr bool operator==(const TowGear &a, const TowGear &b) = default;

    /* Whether this object hangs on it right now. */
    [[nodiscard]] bool pulls(uintptr_t object) const;

    static constexpr auto needs = ol::listOf<menu::addresses::vehicleTowing, ol::addresses::entityObject>;
};
