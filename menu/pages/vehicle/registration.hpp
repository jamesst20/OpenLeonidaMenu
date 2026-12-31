#pragma once

#include "vehicle/keep_vehicle.hpp"

#include "ol/ol.hpp"

/* Lets the garage of the player take vehicles that the game keeps for itself, such as the one-of-a-kind ones. */
extern bool registersAnyVehicle;
extern const ol::Item registrationRow;
extern const ol::Feature registrationFeature;

inline constexpr auto registrationNeeds = ol::listOf<ol::scriptObjectNeeds, menu::values::garageCheck,
                                                     menu::values::garageCheckSpecial, menu::values::garageRequest>;
