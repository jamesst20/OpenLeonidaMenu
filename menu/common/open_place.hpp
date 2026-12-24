#pragma once

#include "ol/ol.hpp"

/* A random place around the player with nothing in between, or just any when there seems to be none. So nobody appears
 * behind a wall, where they could not come out. */
ol::Vec3 openPlaceAround(const ol::Player &player, float nearest, float farthest);
