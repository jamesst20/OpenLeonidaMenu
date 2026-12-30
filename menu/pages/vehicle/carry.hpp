#pragma once

#include "ol/ol.hpp"

/* Takes the nearest vehicle along. */
namespace carry {

enum class Mode : int32_t { Off, Above, Roof, Behind };

extern int32_t mode;
extern const char *const modeNames[];

/* Call when the menu starts. */
void reset();

/* Call every frame. */
void update();

inline constexpr auto needed =
    ol::listOf<ol::nearbyNeeds, ol::Entity::velocityNeeds, menu::natives::entityAttach, menu::natives::entityDetach,
               menu::natives::entityAttached, menu::natives::entityAttachedTo, ol::natives::lastVehicle>;

} // namespace carry
