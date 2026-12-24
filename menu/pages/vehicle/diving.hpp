#pragma once

#include "ol/ol.hpp"

/* Driving on the ground under water, as if the water was not there. */
class Diving {
  public:
    /* Call every frame with the vehicle that should do it, or an empty one. */
    void update(const ol::Player &player, const ol::Vehicle &vehicle);

  private:
    bool hasAir_ = false;
};

inline constexpr auto divingNeeds =
    ol::listOf<ol::Vehicle::engineNeeds, ol::addresses::vehicleRiders, menu::addresses::vehicleSeal,
               menu::addresses::entityWater, menu::addresses::vehicleSetStopped, menu::values::vehicleEngines,
               menu::values::engineBroken, menu::natives::pedMaxBreath>;
