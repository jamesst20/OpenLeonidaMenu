#pragma once

#include "ol/ol.hpp"

/* Everything I spawned: a row for each person, vehicle and object that the menu put in the world */
extern ol::Page madePage;
extern const ol::Feature madeFeature;

inline constexpr auto madeNeeds =
    ol::listOf<menu::natives::entityAttached, ol::Entity::removeNeeds, ol::Player::teleportNeeds>;
