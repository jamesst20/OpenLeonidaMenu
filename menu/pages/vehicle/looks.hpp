#pragma once

#include "ol/ol.hpp"

struct VehicleLook {
    const char *name = "";
    ol::VehicleVariant variant;
};

/* All looks of one model. */
ol::List<const VehicleLook> looksOf(uint64_t model);
