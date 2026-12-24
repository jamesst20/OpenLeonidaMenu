#pragma once

#include "common/fight.hpp"
#include "common/spawned.hpp"

/* Brings attackers in a car or a helicopter. They take their seats one after the other. */
class AttackVehicle {
  public:
    /* In a car that is parked near the player. */
    void sendCar();
    void sendHelicopter();

    void update();

    /* Takes away the helicopter. The car stays on its street. Returns false when there was none. */
    bool remove();
    void forget() { *this = {}; }

    static constexpr auto carNeeds =
        ol::listOf<ol::personNeeds, fightNeeds, ol::natives::pedAccuracy, ol::nearbyNeeds, ol::Vehicle::seatNeeds,
                   ol::Vehicle::engineNeeds, ol::Person::enterNeeds, menu::natives::pedDriverSkill>;
    static constexpr auto helicopterNeeds =
        ol::listOf<carNeeds, ol::vehicleNeeds, ol::Entity::moveNeeds, ol::Entity::removeNeeds, ol::natives::pedVehicle,
                   ol::natives::entityFreeze, menu::natives::pedFlyAfter>;

  private:
    enum class Step : uint8_t {
        None,
        Coming, /* the helicopter loads */
        Boarding,
        Hovering, /* until the rotor turns fast enough */
    };

    void helicopterAppeared(const ol::Vehicle &vehicle);
    void riderAppeared(const ol::Person &person);
    void spawnRider();
    void order(const ol::Person &rider, int32_t seat);
    void giveUp(const char *reason);

    ol::Vehicle vehicle_;
    ol::Person pilot_;
    Spawned<ol::Vehicle, 1> helicopter_;
    Step step_ = Step::None;
    int32_t seat_ = ol::seats::driver; /* for the next one of them */
    int32_t lastSeat_ = ol::seats::driver;
    float hoverSeconds_ = 0.0F; /* left */
};
