#pragma once

#include "ol/ol.hpp"

/* An object around a vehicle that nobody sees: the vehicle still drives or flies, but looks like the object. */
class Shell {
  public:
    /* How the object sits on the vehicle, seen from the middle of the vehicle. */
    struct Place {
        ol::Vec3 offset;
        ol::Vec3 turn; /* degrees */
    };

    void put(const ol::Entity &object, const ol::Vehicle &vehicle, const Place &place);
    void move(const Place &place) const;

    /* The object goes, and the vehicle looks like itself again. */
    void takeOff();

    /* When the menu starts, without touching anything. */
    void forget();

    [[nodiscard]] bool isOn() const { return static_cast<bool>(object_.handle()); }
    [[nodiscard]] const ol::Entity &object() const { return object_; }
    [[nodiscard]] const ol::Vehicle &vehicle() const { return vehicle_; }

    static constexpr auto needs =
        ol::listOf<ol::vehicleNeeds, ol::propNeeds, ol::Entity::removeNeeds, ol::Vehicle::seatNeeds,
                   ol::natives::entityVisible, ol::natives::entityPosition, menu::natives::entityAttach,
                   menu::natives::entityDetach, menu::natives::entityHold, menu::natives::entityCollision,
                   menu::addresses::entityShow>;

  private:
    void attach(const Place &place) const;

    ol::Entity object_;
    ol::Vehicle vehicle_;
};
