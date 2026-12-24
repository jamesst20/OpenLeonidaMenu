#pragma once

#include "ol/ol.hpp"

/* Object Spooner Menu: objects that the player puts in the world */
extern const ol::Page spoonerPage;
extern const ol::Feature spoonerFeature;

/* Puts an object in front of the player. */
void spawnObject(uint64_t model);
