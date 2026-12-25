#pragma once

#include "ol/ol.hpp"

/* A random place around the player with nothing in between, or just any when there seems to be none. So nobody appears
 * behind a wall, where they could not come out. */
ol::Vec3 openPlaceAround(const ol::Player &player, float nearest, float farthest);

/* The place at the end of a way from the player, or just before the wall that is in the way. With no room before the
 * wall it is another place close by. */
ol::Vec3 openPlaceAlong(const ol::Player &player, const ol::Vec3 &way);
