#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

/* Vehicles that crumple more than usual in a crash. */
namespace softBody {

bool isOn();

} // namespace softBody

extern const Rows softBodyRows;
extern const ol::Feature softBodyFeature;
