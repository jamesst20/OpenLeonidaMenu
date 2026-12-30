#pragma once

#include "common/fixed_list.hpp"

#include "ol/vehicle_room.hpp"

/* Somebody in a vehicle. */
struct Rider {
    ol::Person person;
    int32_t seat = ol::seats::driver;

    friend bool operator==(const Rider &a, const Rider &b) = default;
};

using Riders = FixedList<Rider, 16>;

/* Everybody in a vehicle, the driver first. The game does not tell it, so this asks the people around it. */
Riders ridersOf(const ol::Vehicle &vehicle);

/* Empty when nobody drives it. */
ol::Person driverOf(const ol::Vehicle &vehicle);

/* Whether that model could go on where the old one is, or high above it: no boat on a road, no car in the sky. */
bool canTakeOver(const ol::Vehicle &old, ol::VehicleModel model, bool intoTheSky = false);

/*
 * Puts a vehicle of another model in the place of one that drives: with the same speed, direction and spin, and with
 * the same people in the same seats.
 *
 * The new one is loaded and finished out of sight, above the old one. All the rest happens within one frame. Until then
 * nothing touches the old one, and it is put back as it was when somebody could not change over.
 *
 * Who has no seat in the new one goes away with the old one if they belong to the life on the streets. For anybody
 * else the old one stays behind, with them in it.
 */
class VehicleSwap {
  public:
    enum class Result : uint8_t { Done, NotLoaded, Refused, NoRoom, NoSeats, StillFlying, DriverLeft, Failed };

    struct Order {
        ol::Vehicle old;
        ol::Person driver;
        ol::VehicleModel model = ol::VehicleModel::None;
        ol::VehicleVariant look;
        bool intoTheSky = false;   /* an aircraft goes on high above, and is fast enough to stay there */
        bool leavesOldOne = false; /* at the side of the road, or else it is gone */
        void (*dress)(const ol::Vehicle &vehicle) = nullptr; /* before anybody sees it */
        void (*done)(const Order &order, const ol::Vehicle &vehicle, Result result) = nullptr;
    };

    /* Returns false while another vehicle loads. One that was ordered before and still waits is given up. */
    bool start(const Order &order);

    /* Gives up what was ordered, unless the people are just changing over. */
    void cancel();

    /* Without touching anything, as after a loading screen. */
    void forget();

    /* Call it every frame. */
    void update();

    [[nodiscard]] bool isBusy() const { return step_ != Step::None; }

  private:
    enum class Step : uint8_t { None, Loading, Finishing, WaitingForParts, WaitingForRoom, ChangingOver, Going };

    /* How the old one moved. */
    struct Motion {
        ol::VehiclePose pose;
        ol::VehicleSize size;
        ol::Vec3 velocity;
        ol::Vec3 spin;
        bool isOnGround = false;
    };

    /* One of the riders, and the seat in the new one. */
    struct Change {
        Rider rider;
        int32_t seat = noSeat;
    };
    static constexpr int32_t noSeat = -2;

    void next(Step step);
    void finish(const ol::Vehicle &vehicle, Result result);
    void giveUp(Result result);

    static void loaded(const ol::Vehicle &vehicle, ol::VehicleResult result);
    void discardNew();
    void followOld() const;

    [[nodiscard]] bool isStillDriven() const;
    [[nodiscard]] bool isIn(const Change &change) const { return change.rider.person.vehicle() == new_; }

    /* What will happen. */
    [[nodiscard]] Motion motionOfOld() const;
    [[nodiscard]] bool planSeats();
    [[nodiscard]] bool planPlace();
    [[nodiscard]] bool planSky();
    [[nodiscard]] bool planBehind();

    [[nodiscard]] Result tryToChange();
    void changeOver();
    void waitForEverybody(uint32_t frames);
    void finishChange();
    void undo();
    void leaveOldBehind() const;
    void keepSpeed() const;
    void holdUp();

    Order order_;
    Step step_ = Step::None;
    uint32_t since_ = 0; /* a paced frame */
    ol::Vehicle new_;
    FixedList<Change, 16> changes_;
    bool leavesOld_ = false;
    ol::VehiclePose behind_; /* for the old one, if it stays */
    Motion before_;          /* of the old one */
    Motion after_;           /* of the new one */

    ol::Vehicle starting_; /* a helicopter whose blades are still slow */
    uint32_t startedAt_ = 0;
};

/* For the player, or nullptr when it worked. */
const char *reasonOf(VehicleSwap::Result result);

inline constexpr auto vehicleSwapNeeds =
    ol::listOf<ol::vehicleNeeds, ol::nearbyNeeds, ol::rayNeeds, ol::natives::entityMove, ol::Entity::turnNeeds,
               ol::Entity::velocityNeeds, ol::Entity::spinNeeds, ol::Entity::removeNeeds, ol::Entity::keepNeeds,
               ol::natives::entityFreeze, ol::natives::entityVisible, menu::natives::entityCollision,
               ol::natives::vehicleStartEngine, ol::natives::vehicleKeepEngine, ol::Vehicle::seatNeeds,
               ol::Person::enterNeeds, ol::natives::pedVehicle, ol::natives::entityHealth, menu::natives::pedSeat>;
