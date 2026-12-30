#pragma once

#include "ol/ol.hpp"

struct VehicleLook {
    const char *name = "";
    ol::VehicleVariant variant;
};

/* All looks of one model. */
ol::List<const VehicleLook> looksOf(uint64_t model);

/* The model that a look from looksOf() is of. */
uint64_t modelOf(const VehicleLook &look);

/* The one without dirt, rust or a company's logo. Empty when the game has none, or when it is not known. */
ol::VehicleVariant cleanLookOf(ol::VehicleModel model);
