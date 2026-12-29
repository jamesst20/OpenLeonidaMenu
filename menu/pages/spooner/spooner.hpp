#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

/* Objects that the player puts in the world */
extern const Rows spawnObjectRows;
extern const Rows spawnedThingRows;
extern const ol::Feature spoonerFeature;

/* Puts an object in front of the player. */
void spawnObject(uint64_t model);
