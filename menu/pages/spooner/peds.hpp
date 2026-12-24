#pragma once

#include "ol/ol.hpp"

extern ol::Page pedsPage;
extern const ol::Feature pedsFeature;

extern const ol::Page animalsPage;

/* In front of the player, looking at them. */
void spawnPed(uint64_t model);

/* Those that are still there, the oldest first. */
ol::List<const ol::Person> spawnedPeds();

/* These return false when there was nobody. */
bool deleteLastPed();
bool deleteAllPeds();
