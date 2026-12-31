#pragma once

#include "ol/ol.hpp"

/* Holds a vehicle where it is. With a driver in it, the game's own freeze does nothing. */
class Standstill {
  public:
    /* Call it in every frame. A teleport moves it all the same. */
    void hold(const ol::Entity &vehicle);

    /* The next hold() starts where the vehicle is then. */
    void end() { vehicle_ = {}; }

    static constexpr auto needed =
        ol::listOf<ol::natives::entityMove, ol::natives::entitySpin, ol::Entity::velocityNeeds>;

  private:
    ol::Entity vehicle_;
    ol::Vec3 place_;
};
