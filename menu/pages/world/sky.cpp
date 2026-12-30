#include "world/world.hpp"

#include "common/entity_data.hpp"
#include "common/fixed_list.hpp"
#include "particles/particles.hpp"

using namespace ol;

namespace {

/* --- No gravity and bouncing ----------------------------------------------------------------- */

bool noGravity;
bool bouncy;
int32_t bounce; /* percent */

/* Parked cars do not take a speed until something wakes them. */
void setAfloat(const Entity &vehicle) {
    constexpr float height = 4.0F; /* metres */
    constexpr float upSpeed = 2.5F;
    Vec3 velocity = vehicle.velocity();
    velocity.z = vehicle.height() < height ? upSpeed : gravity * frameSeconds();
    vehicle.setVelocity(velocity);
}

void bounceUp(const Entity &vehicle) {
    constexpr float onGround = 1.2F; /* metres */
    constexpr float fullSpeed = 10.0F;
    Vec3 velocity = vehicle.velocity();
    if (velocity.z <= 0.0F && vehicle.height() < onGround) {
        velocity.z = fullSpeed * static_cast<float>(bounce) / 100.0F;
        vehicle.setVelocity(velocity);
    }
}

/* --- Black hole ------------------------------------------------------------------------------ */

bool holeOn;
int32_t holeStrength;
int32_t holePulls;
int32_t holeDistance; /* metres */
bool holeFollows;

namespace pulls {

constexpr int32_t everything = 0;
constexpr int32_t vehicles = 1;
constexpr int32_t people = 2;
constexpr int32_t animals = 3;
constexpr int32_t objects = 4;
constexpr const char *names[] = {"Everything", "Vehicles", "People", "Animals", "Objects", nullptr};

} // namespace pulls

constexpr float holeRadius = 3.0F; /* what is in here stays */
Vec3 hole;

void pull(const Entity &entity) {
    constexpr float speedPerStrength = 12.0F; /* metres per second, in each second */
    const Vec3 way = hole - entity.position();
    if (way.length() < holeRadius) {
        entity.setVelocity({});
        return;
    }
    const float speed = static_cast<float>(holeStrength) * speedPerStrength;
    const Vec3 change = (way.normalized() * speed) + Vec3{.z = gravity};
    entity.setVelocity(entity.velocity() + (change * frameSeconds()));
}

/* Walking people do not take a speed, so they fall over first. */
void pullPerson(const Entity &person) {
    constexpr uint32_t knockFrames = 45;
    const bool isAnimal = person.asPerson().isAnimal();
    if ((holePulls == pulls::people && isAnimal) || (holePulls == pulls::animals && !isAnimal)) {
        return;
    }
    if (frameNumber() % knockFrames == 0) {
        knockOverAt(person.position());
    }
    pull(person);
}

/* The objects in the pull of the hole. There can be more around than the game has handles for, so only some. */
class PulledObjects {
  public:
    void update() {
        constexpr uint32_t framesBetween = 15;
        if (frameNumber() % framesBetween == 0) {
            forgetGone();
            nearest_.clear();
            eachObjectNear(EntityKind::Object, reach, [](uintptr_t object) { pulled().consider(object); });
            for (const Near &each : nearest_) {
                add(each.object);
            }
        }
        for (const Pulled &each : objects_) {
            menu::natives::entityWake.call(each.entity); /* the game leaves them asleep until something touches them */
            pull(each.entity);
        }
    }

    void clear() { objects_.clear(); }

    static PulledObjects &pulled() {
        static PulledObjects objects;
        return objects;
    }

  private:
    struct Pulled {
        Entity entity;
        uintptr_t object = 0;
    };

    struct Near {
        uintptr_t object = 0;
        float distance = 0.0F;
    };

    /* What is far away makes room for others. */
    void forgetGone() {
        constexpr float far = 3.0F * reach;
        const Vec3 center = Player::current().position();
        for (int32_t i = objects_.size() - 1; i >= 0; i--) {
            const bool isGone = objects_[i].entity.object() != objects_[i].object || isRemoved(objects_[i].object);
            if (isGone || objects_[i].entity.distanceTo(center) > far) {
                objects_.remove(i);
            }
        }
    }

    bool has(uintptr_t object) const {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const Pulled &each : objects_) {
            if (each.object == object) {
                return true;
            }
        }
        return false;
    }

    /* What somebody holds stays with them. */
    void consider(uintptr_t object) {
        const float distance = objectPosition(object).distance(Player::current().position());
        if ((nearest_.isFull() && distance >= nearest_[nearest_.size() - 1].distance) || isAttached(object) ||
            has(object)) {
            return;
        }
        int32_t place = nearest_.size();
        while (place > 0 && nearest_[place - 1].distance > distance) {
            place--;
        }
        if (nearest_.isFull()) {
            nearest_.remove(nearest_.size() - 1);
        }
        nearest_.insert(place, {.object = object, .distance = distance});
    }

    void add(uintptr_t object) {
        if (objects_.isFull()) {
            return;
        }
        if (const Entity entity = Entity::of(object); entity.handle()) {
            objects_.add({.entity = entity, .object = object});
        }
    }

    static constexpr int32_t most = 128;
    static constexpr float reach = 40.0F; /* metres */

    FixedList<Pulled, most> objects_;
    FixedList<Near, most> nearest_; /* those that are not pulled yet */
};

/* Where the player looks, but not in the ground. */
void placeHole() {
    Vec3 forward = cameraForward();
    forward.z = forward.z > 0.0F ? forward.z : 0.0F;
    hole = Player::current().position() + (forward * static_cast<float>(holeDistance));
    hole.z += holeRadius * 2.0F;
}

void updateHole() {
    constexpr float reach = 80.0F; /* metres */
    static bool isPlaced;
    if (holeOn && (!isPlaced || holeFollows)) {
        placeHole();
    }
    isPlaced = holeOn;
    if (!holeOn) {
        PulledObjects::pulled().clear();
        return;
    }
    const bool isEverything = holePulls == pulls::everything;
    if (isEverything || holePulls == pulls::vehicles) {
        eachNear(EntityKind::Vehicle, reach, pull);
    }
    if (isEverything || holePulls == pulls::people || holePulls == pulls::animals) {
        eachNear(EntityKind::Person, reach, pullPerson);
    }
    if (isEverything || holePulls == pulls::objects) {
        PulledObjects::pulled().update();
    }
}

/* --- Meteors and fireworks ------------------------------------------------------------------- */

bool meteorShower;
bool fireworks;

/* Somewhere in front of the camera. */
Vec3 showPlace() {
    constexpr float ahead = 45.0F; /* metres */
    constexpr float radius = 25.0F;
    const Vec3 middle = Player::current().position() + (cameraForward().horizontal().normalized() * ahead);
    return randomAround(middle, 0.0F, radius);
}

/* It falls at an angle, with fire behind it. */
class Meteor {
  public:
    [[nodiscard]] bool isFalling() const { return isFalling_; }

    void drop() {
        constexpr float height = 80.0F; /* metres */
        ground_ = Player::current().position().z;
        position_ = showPlace() - (direction * height);
        isFalling_ = true;
    }

    void update() {
        constexpr float speed = 70.0F; /* metres per second */
        constexpr uint32_t trailFrames = 2;
        if (!isFalling_) {
            return;
        }
        position_ += direction * (speed * frameSeconds());
        isFalling_ = position_.z > ground_;
        if (!isFalling_ || frameNumber() % trailFrames == 0) {
            explodeByNobodyAt(position_, ExplosionKind::Rocket, 1.0F);
        }
    }

  private:
    static constexpr Vec3 direction = {.x = -0.4F, .z = -1.0F};

    Vec3 position_;
    float ground_ = 0.0F;
    bool isFalling_ = false;
};

Meteor meteors[4];

void updateMeteors() {
    constexpr uint32_t framesBetween = 40;
    bool isNext = meteorShower && frameNumber() % framesBetween == 0;
    for (Meteor &meteor : meteors) {
        if (isNext && !meteor.isFalling()) {
            meteor.drop();
            isNext = false;
        }
        meteor.update();
    }
}

void lightFirework() {
    constexpr float lowest = 15.0F; /* metres */
    constexpr float highest = 30.0F;
    constexpr float damage = 1.0F; /* less makes them smaller */
    const Vec3 up = {.z = randomBetween(lowest, highest)};
    explodeByNobodyAt(showPlace() + up, ExplosionKind::Firework, damage);
}

/* --- Money rain ------------------------------------------------------------------------------- */

bool moneyRain;

/* The notes flutter down around the player. */
void dropMoney() {
    constexpr float radius = 10.0F; /* metres */
    constexpr float lowest = 4.0F;
    constexpr float highest = 8.0F;
    if (loadParticles(cashBurst.file)) {
        const Vec3 up = {.z = randomBetween(lowest, highest)};
        burstParticleAt(cashBurst, randomAround(Player::current().position(), 0.0F, radius) + up, 1.0F);
    }
}

/* --- The page -------------------------------------------------------------------------------- */

void frame() {
    constexpr uint32_t fireworkFrames = 12;
    constexpr uint32_t moneyFrames = 10;
    constexpr float radius = 60.0F; /* metres */
    updateHole();
    updateMeteors();
    if (fireworks && frameNumber() % fireworkFrames == 0) {
        lightFirework();
    }
    if (moneyRain && frameNumber() % moneyFrames == 0) {
        dropMoney();
    }
    if (noGravity) {
        eachNear(EntityKind::Vehicle, radius, setAfloat);
    }
    if (bouncy) {
        eachNear(EntityKind::Vehicle, radius, bounceUp);
        if (const Vehicle own = Player::current().vehicle()) {
            bounceUp(own);
        }
    }
}

constexpr IntRange strengthRange = {.min = 1, .max = 10, .step = 1, .initial = 4};
constexpr IntRange distanceRange = {.min = 10, .max = 80, .step = 5, .initial = 25};
constexpr IntRange bounceRange = {.min = 10, .max = 100, .step = 10, .initial = 50};

constexpr Setting settings[] = {
    {"hole_strength", holeStrength, strengthRange},
    {"hole_pulls", holePulls, pulls::names, pulls::everything},
    {"hole_distance", holeDistance, distanceRange},
    {"hole_follows", holeFollows, false},
    {"bounce", bounce, bounceRange},
};

constexpr const OffsetId *moveNeeds = needs<nearbyNeeds, Entity::velocityNeeds, natives::entityHeight>;
constexpr const OffsetId *holeNeeds =
    needs<nearbyNeeds, Entity::velocityNeeds, menu::addresses::entityAttachment, menu::natives::entityWake>;

constexpr Item gravityItems[] = {
    Toggle("No gravity", noGravity)
        .foundBy("zero")
        .needs(moveNeeds)
        .about("Vehicles within 60 m float a few metres above the ground"),
    Toggle("Bouncy vehicles", bouncy).needs(moveNeeds).about("Vehicles within 60 m, and yours, bounce like a ball"),
    Number("Bounce strength", bounce, bounceRange, "%").partOf(bouncy).needs(moveNeeds).about("How high they bounce"),
};

constexpr Item blackHoleItems[] = {
    Toggle("Black hole", holeOn).needs(holeNeeds).about("Pulls things within 80 m to a place in front of you"),
    Number("Black hole strength", holeStrength, strengthRange)
        .partOf(holeOn)
        .needs(holeNeeds)
        .about("How hard it pulls"),
    Choice("Black hole pulls", holePulls, pulls::names)
        .partOf(holeOn)
        .needs(holeNeeds)
        .about("The black hole leaves everything else alone"),
    Number("Black hole distance", holeDistance, distanceRange, " m")
        .partOf(holeOn)
        .needs(holeNeeds)
        .about("How far in front of you it is"),
    Toggle("Black hole follows my view", holeFollows)
        .partOf(holeOn)
        .needs(holeNeeds)
        .about("It moves to where you look; otherwise it stays where it started"),
};

constexpr Item skyItems[] = {
    Toggle("Meteor shower", meteorShower)
        .needs(needs<natives::explosion>)
        .about("They explode where they land, in front of you"),
    Toggle("Fireworks", fireworks).needs(needs<natives::explosion>).about("They go off in the sky in front of you"),
    Toggle("Money rain", moneyRain)
        .needs(needs<particleNeeds, natives::particleStartAt>)
        .about("Only to look at: you cannot pick up the notes"),
};

} // namespace

const Feature skyFeature = {.settings = settings, .frame = frame};

const Rows gravityRows = gravityItems;
const Rows blackHoleRows = blackHoleItems;
const Rows skyRows = skyItems;
