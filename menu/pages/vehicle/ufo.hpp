#pragma once

#include "vehicle/shell.hpp"

#include "ol/ol.hpp"

/* A saucer to fly: a helicopter that nobody sees, with the saucer around it. */

extern bool ufoOn;
void switchUfo(const ol::Item &item);

extern const ol::Feature ufoFeature;

inline constexpr auto ufoNeeds = ol::listOf<Shell::needs, ol::natives::pedIntoVehicle>;
