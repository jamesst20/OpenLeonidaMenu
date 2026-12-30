#include "vehicle/heavy_car.hpp"
#include "vehicle/plane_flight.hpp"
#include "vehicle/stunts.hpp"
#include "vehicle/tow_gear.hpp"

#include "bodyguard/bodyguard.hpp"
#include "common/entity_data.hpp"
#include "common/fixed_list.hpp"
#include "common/vehicle_room.hpp"

using namespace ol;

namespace {

int32_t weight;

constexpr const char *weightNames[] = {"Off", "3 times", "10 times", "20 times", nullptr};
constexpr float weights[] = {1.0F, 3.0F, 10.0F, 20.0F};
static_assert(count(weightNames) == count(weights) + 1, "one weight for each name");

/* Of the speed that a crash takes from a vehicle, what it keeps when it is so many times as heavy as the other one.
 * The other one gets the same speed on top. */
float shareFor(int32_t choice) {
    const float times = weights[choice];
    return (times - 1.0F) / (times + 1.0F);
}

VehicleKind kindOf(const Entity &vehicle) {
    const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(vehicle.model()));
    return info ? info->kind : VehicleKind::Sedan;
}

/* The vehicles that were pushed last. One that does not get out of the way is against a wall, and then the player's
 * vehicle has to stop as well. */
class PushedVehicles {
  public:
    bool mayPush(const Entity &vehicle) {
        constexpr uint32_t mostTimes = 6;
        constexpr uint32_t restFrames = 30;
        Pushed &pushed = find(vehicle);
        if (frameNumber() - pushed.last > restFrames) {
            pushed.times = 0;
        }
        pushed.last = frameNumber();
        if (pushed.times == mostTimes) {
            return false;
        }
        pushed.times++;
        return true;
    }

  private:
    struct Pushed {
        Entity vehicle;
        uint32_t times = 0;
        uint32_t last = 0;
    };

    Pushed &find(const Entity &vehicle) {
        for (Pushed &pushed : list_) {
            if (pushed.vehicle == vehicle) {
                return pushed;
            }
        }
        if (list_.isFull()) {
            list_.remove(0);
        }
        list_.add({.vehicle = vehicle, .times = 0, .last = frameNumber()});
        return list_[list_.size() - 1];
    }

    FixedList<Pushed, 12> list_;
};

/* A crash of the player's vehicle. */
struct Crash {
    Vehicle own;
    Vec3 place;
    Vec3 way;  /* the direction in which it drove */
    Vec3 lost; /* metres per second, along the ground */
    FixedList<Entity, 4> others;
};

Crash crash;
PushedVehicles pushed;

/* Guards drive close to the player, and should not pay for that. */
bool hasGuard(const Entity &vehicle) {
    static Entity searched;
    static bool isFound;
    searched = vehicle;
    isFound = false;
    eachGuard([](const Person &guard) { isFound = isFound || guard.vehicle() == searched; });
    return isFound;
}

bool canBePushed(const Entity &other) {
    constexpr float ahead = 0.2F; /* of the direction: also a long one that is hit near its end */
    const Vec3 way = (other.position() - crash.place).horizontal().normalized();
    return way.dot(crash.way) > ahead && kindOf(other) != VehicleKind::Train && !isAttached(other.object()) &&
           !TowGear::of(crash.own).pulls(other.object()) && !TowGear::of(other).pulls(crash.own.object()) &&
           !hasGuard(other);
}

/* The game only says so while they are inside each other, and a crash has often thrown them apart by then. */
bool isTouched(const Entity &other) {
    constexpr float gap = 0.5F; /* metres */
    return menu::natives::entityTouching.call<bool>(crash.own, other) || areWithin(gap, crash.own, other.asVehicle());
}

void addTouched(const Entity &other) {
    if (!crash.others.isFull() && canBePushed(other) && isTouched(other) && pushed.mayPush(other)) {
        crash.others.add(other);
    }
}

/* Changes the velocity of the player's vehicle, but never to more than before the crash. Returns false when it touches
 * nobody. */
bool pushThrough(Vec3 &velocity) {
    constexpr float reach = 15.0F; /* metres between the middles of the longest vehicles */
    constexpr float lift = 0.15F;  /* of the push */
    crash.others.clear();
    eachNear(EntityKind::Vehicle, reach, addTouched);
    if (crash.others.isEmpty()) {
        return false;
    }
    const Vec3 kept = crash.lost * shareFor(weight);
    Vec3 push = kept * (1.0F / static_cast<float>(crash.others.size()));
    push.z = push.horizontalLength() * lift;
    for (const Entity &other : crash.others) {
        other.setVelocity(other.velocity() + push);
    }
    velocity = velocity + kept;
    crash.own.setVelocity(velocity);
    return true;
}

class OwnVehicle {
  public:
    void update(const Vehicle &vehicle) {
        constexpr uint32_t mostFrames = 2; /* the menu misses some */
        constexpr float farthest = 20.0F;  /* metres, or else it was a teleport */
        Vec3 velocity = vehicle.velocity();
        const Vec3 place = vehicle.position();
        const bool isSame =
            vehicle == vehicle_ && frameNumber() - seen_ <= mostFrames && place.distance(place_) < farthest;
        vehicle_ = vehicle;
        place_ = place;
        seen_ = frameNumber();
        if (!isSame || !isStillCrashing(velocity) || (hasCrashed(velocity) && pushThrough(velocity))) {
            expected_ = velocity;
            crashFrames_ = 0;
        }
    }

    void forget() { vehicle_ = {}; }

  private:
    /* A crash can take the speed in several steps, and the other vehicle may be touched a bit later. Until then this
     * remembers how fast the vehicle would be if it had only braked. */
    bool isStillCrashing(const Vec3 &velocity) {
        constexpr float mostBraking = 15.0F; /* metres per second, in each second */
        constexpr uint32_t longestCrash = 10;
        const float braked = mostBraking * frameSeconds();
        const Vec3 way = expected_.horizontal().normalized();
        if (way.dot(expected_ - velocity) <= braked || crashFrames_ == longestCrash) {
            return false;
        }
        expected_ = expected_ - (way * braked);
        crashFrames_++;
        return true;
    }

    /* Fills in the crash. */
    bool hasCrashed(const Vec3 &velocity) const {
        constexpr float leastSpeed = 4.0F; /* metres per second */
        constexpr float leastLoss = 0.7F;  /* metres per second */
        constexpr float mostLoss = 120.0F;
        crash.own = vehicle_;
        crash.place = place_;
        crash.way = expected_.horizontal().normalized();
        crash.lost = (expected_ - velocity).horizontal();
        const float loss = crash.lost.length();
        return expected_.horizontalLength() > leastSpeed && loss > leastLoss && loss < mostLoss;
    }

    Vehicle vehicle_;
    Vec3 expected_; /* the velocity without a crash */
    Vec3 place_;
    uint32_t seen_ = 0;
    uint32_t crashFrames_ = 0;
};

OwnVehicle ownVehicle;

/* The vehicle that the player drives on the ground or on water, or an empty one. */
Vehicle drivenVehicle() {
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    if (!vehicle || planeFlight::isFlying() || stunts::isStopping() ||
        menu::natives::pedSeat.call<int32_t>(player) != seats::driver) {
        return {};
    }
    const VehicleKind kind = kindOf(vehicle);
    const bool isHeavyAlready = kind == VehicleKind::Train;
    const bool isAircraft = kind == VehicleKind::Helicopter || kind == VehicleKind::Plane;
    return isHeavyAlready || isAircraft ? Vehicle() : vehicle;
}

void frame() {
    if (const Vehicle vehicle = weight != 0 ? drivenVehicle() : Vehicle()) {
        ownVehicle.update(vehicle);
    } else {
        ownVehicle.forget();
    }
}

constexpr Setting settings[] = {{"heavy_car", weight, weightNames, 0}};

constexpr Item items[] = {
    Choice("Heavy car", weight, weightNames)
        .foundBy("ram mass weight vehicle")
        .needs(needs<Entity::velocityNeeds, nearbyNeeds, menu::natives::entityTouching, menu::natives::pedSeat,
                     menu::addresses::entityAttachment, TowGear::needs>)
        .about("In a crash other vehicles fly off and yours drives on; it handles as always"),
};

} // namespace

const Rows heavyCarRows = items;
const Feature heavyCarFeature = {.settings = settings, .frame = frame};
