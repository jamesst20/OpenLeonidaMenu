#pragma once

#include "bodyguard/trail.hpp"

#include "ol/ol.hpp"

/* Where the vehicles of the convoy appear: on the road behind the player, and never on top of others. */
namespace convoyPlaces {

/* How much longer it may be than a car, in metres. */
float extraLength(ol::VehicleModel model);

/* Whether the player would see something appear or vanish there. */
bool isInView(const ol::Vec3 &place);

/* On the road that the player drove, at least that many metres behind them. nullptr when there is no room. */
const Trail::Point *onRoad(const Trail &trail, const ol::Vec3 &player, float distance, ol::VehicleModel model);

/* Behind another vehicle or beside it. Returns false when something stands everywhere. */
bool near(const ol::Vehicle &other, ol::VehicleModel model, Trail::Point &place);

} // namespace convoyPlaces
