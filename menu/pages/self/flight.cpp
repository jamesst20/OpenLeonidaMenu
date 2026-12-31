#include "self/self.hpp"

#include "common/fixed_list.hpp"
#include "common/sound_loop.hpp"
#include "common/water.hpp"
#include "spooner/objects.hpp"

using namespace ol;

namespace {

/* --- Walk on water or air -------------------------------------------------------------------- */

int32_t walkOn;
bool carpet;

constexpr int32_t onWater = 1;
constexpr int32_t onAir = 2;
constexpr const char *walkNames[] = {"Off", "Water", "Air", nullptr};

constexpr float feet = 1.0F;           /* metres below the middle of the player */
constexpr float preparedBelow = 10.0F; /* where the objects wait */

/* An object that is made when it is needed. Only one of them loads at a time. */
class LateProp {
  public:
    explicit constexpr LateProp(uint64_t model, void (*prepare)(const Entity &prop), bool isLying = false)
        : model_(model), prepare_(prepare), isLying_(isLying) {}

    /* Returns whether it exists, and asks for it when it does not. */
    bool isReady(const Vec3 &position) {
        if (prop_) {
            return true;
        }
        const PropRequest request = {
            .model = model_,
            .position = position,
            .forward = Player::current().forward(),
            .lying = isLying_,
        };
        if (!loading_ && requestProp(request, arrived)) {
            loading_ = this;
        }
        return false;
    }

    void remove() {
        prop_.remove();
        prop_ = {};
    }

    [[nodiscard]] const Entity &prop() const { return prop_; }

  private:
    static void arrived(const Entity &prop) {
        loading_->prop_ = prop;
        if (prop) {
            prop.setFrozen(true);
            loading_->prepare_(prop);
        }
        loading_ = nullptr;
    }

    static inline LateProp *loading_ = nullptr;

    uint64_t model_;
    void (*prepare_)(const Entity &prop);
    Entity prop_;
    bool isLying_;
};

/* What the player walks on: two flat objects that nobody sees. They take turns, as the player would move along with the
 * one under their feet. */
class Floor {
  public:
    bool isReady(const Vec3 &position) { return halves_[0].isReady(position) && halves_[1].isReady(position); }

    /* Puts the other one under the feet when they get too far from the middle of this one. */
    void follow(const Vec3 &to) {
        constexpr Vec3 step = {.x = 0.8F, .y = 2.4F, .z = 0.15F}; /* metres to its side, along it and up */
        const Entity &under = halves_[under_].prop();
        const Vec3 off = topOf(under) - to;
        if (isMore(off.dot(under.right()), step.x) || isMore(off.dot(under.forward()), step.y) ||
            isMore(off.z, step.z)) {
            under_ = 1 - under_;
            const Entity &next = halves_[under_].prop();
            jump(next, next.position() + to - topOf(next));
        }
    }

    /* Takes whoever stands on it along. */
    void lift(float by) const {
        const Entity &under = halves_[under_].prop();
        under.setPosition(under.position() + Vec3{.z = by});
    }

    void remove() {
        for (LateProp &half : halves_) {
            half.remove();
        }
    }

    [[nodiscard]] bool isThere() const { return halves_[0].prop().handle() || halves_[1].prop().handle(); }

  private:
    static void hide(const Entity &prop) { prop.setVisible(false); }
    static bool isMore(float off, float step) { return off > step || off < -step; }

    /* Without a jump, the game takes the way as a movement and carries along who stands on it. */
    static void jump(const Entity &prop, const Vec3 &position) {
        constexpr bool isJump = true;
        natives::entityMove.call(prop, position, 1, isJump, 0, 0);
    }

    /* The middle of its top. */
    static Vec3 topOf(const Entity &prop) {
        Vec3 position = prop.position();
        if (const Bounds bounds = propBounds(prop)) {
            const float x = (bounds.min.x + bounds.max.x) / 2.0F;
            const float y = (bounds.min.y + bounds.max.y) / 2.0F;
            position += ((prop.right() * x) + (prop.forward() * y)).horizontal();
            position.z += bounds.max.z;
        }
        return position;
    }

    LateProp halves_[2] = {LateProp(steelSheet, hide), LateProp(steelSheet, hide)};
    int32_t under_ = 0;
};

void letThrough(const Entity &prop) {
    menu::natives::entityCollision.call(prop, false, 0, 1);
}

Floor ground;
bool isOnFloor;    /* the game asks for it on another thread */
bool isAboveWater; /* and walks on it */

/* The floor is a sheet of steel, and would sound like one. */
const CodeHook footsteps(menu::addresses::footstepSounds, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57},
                         [](Registers &registers) {
                             constexpr uintptr_t partField = 0x40;
                             constexpr uintptr_t ownerField = 0xb0;
                             constexpr uintptr_t countField = 0x148; /* of the new ones */
                             const uintptr_t owner =
                                 memory::readPointer(memory::readPointer(registers.rdi + partField) + ownerField);
                             if (!isOnFloor || owner != memory::readPointer(addresses::playerPed.get())) {
                                 return CodeHook::Next::GoOn;
                             }
                             memory::write<int32_t>(registers.rdi + countField, 0);
                             return CodeHook::Next::Return;
                         });

LateProp board(surfboard, letThrough, true); /* what the magic carpet looks like */

/* It stands on its end by itself, with the fins to the front. So its front points down, and its own up is the way it
 * points: where the player looks. */
void moveBoard(const Player &player, Vec3 to) {
    if (const Bounds bounds = propBounds(board.prop())) {
        const Vec3 ahead = player.forward().horizontal().normalized();
        const Vec3 rotation = {.x = -pi / 2.0F, .z = headingOf(ahead.x, ahead.y)};
        constexpr int32_t usualOrder = 2;
        natives::entityRotate.call(board.prop().handle(), rotation, usualOrder, true);
        to += ahead * (-(bounds.min.z + bounds.max.z) / 2.0F);
        to.z += bounds.min.y;
        board.prop().setPosition(to);
    }
}

/* Without the waves, so that the floor lies still. On land it is somewhere below. */
void findWaterLevel(const Vec3 &position, float &level) {
    if (!menu::natives::calmWaterHeight.call<bool>(position, &level)) {
        level = position.z - feet - preparedBelow;
    }
}

bool isInAir() {
    return carpet || walkOn == onAir;
}

float airLevel;
constexpr float carpetRise = 1.0F; /* metres, so that the board is not in the ground */
float riseLeft;

/* Finds the height to walk at. Returns false when the player walks as always. */
bool walkLevel(const Player &player, float &level) {
    static bool wasInAir;
    if (!player || player.vehicle() || (!isInAir() && walkOn != onWater)) {
        wasInAir = false;
        return false;
    }
    const Vec3 position = player.position();
    if (!isInAir()) {
        wasInAir = false;
        findWaterLevel(position, level);
        return true;
    }
    if (!wasInAir) {
        airLevel = position.z - feet;
        riseLeft = carpet ? carpetRise : 0.0F;
        wasInAir = true;
    }
    level = airLevel;
    return true;
}

/* The carpet starts under the feet and carries the player up. */
void rise() {
    constexpr float speed = 1.5F; /* metres per second */
    if (riseLeft > 0.0F) {
        const float most = speed * frameSeconds();
        const float step = most < riseLeft ? most : riseLeft;
        riseLeft -= step;
        airLevel += step;
        ground.lift(step);
    }
}

void walk(const Player &player) {
    constexpr float swimming = 0.3F; /* metres above the level */
    constexpr float stepHeight = 0.5F;
    constexpr float boardDepth = 0.35F; /* with its fins */
    float level = 0.0F;
    isOnFloor = false;
    isAboveWater = false;
    if (!walkLevel(player, level)) {
        ground.remove();
        board.remove();
        return;
    }
    footsteps.install();
    Vec3 position = player.position();
    const Vec3 below = {.x = position.x, .y = position.y, .z = level};
    const Vec3 waiting = {.x = position.x, .y = position.y, .z = level - preparedBelow};
    const bool isReady = ground.isReady(waiting);
    if (isReady) {
        ground.follow(below);
        rise();
    }
    if (!carpet) {
        board.remove();
    } else if (isReady && board.isReady(waiting) && carpetRise - riseLeft >= boardDepth) {
        moveBoard(player, below);
    }
    const float height = position.z - level;
    if (!isReady && !isInAir()) {
        return; /* they swim until there is something to stand on */
    }
    if (height < (isReady ? swimming : feet)) {
        position.z = level + feet;
        player.setVelocity({});
        player.setPosition(position);
        return;
    }
    isOnFloor = isReady && height < feet + stepHeight;
    isAboveWater = !isInAir() && height < preparedBelow;
}

/* --- Smash ----------------------------------------------------------------------------------- */

/* Everything that the smash throws away from the player. */
class Shockwave {
  public:
    void start(const Vec3 &center) {
        center_ = center;
        framesLeft_ = flyFrames;
        thrown_.clear();
        eachNear(EntityKind::Vehicle, radius, add);
        eachNear(EntityKind::Person, radius, add);
        for (const Thrown &each : thrown_) {
            if (each.entity.kind() == EntityKind::Person) {
                constexpr float before = 0.6F; /* metres; straight below them it would throw them up */
                knockOverAt(each.entity.position() - (awayFrom(center, each.entity) * before));
            } else {
                each.entity.wake();
            }
        }
    }

    /* For some frames, as the fall that starts in the first one slows them down. */
    void update() {
        if (framesLeft_ == 0) {
            return;
        }
        framesLeft_--;
        for (const Thrown &each : thrown_) {
            if (each.entity) {
                each.entity.setVelocity(each.velocity);
            }
        }
    }

    [[nodiscard]] bool isRunning() const { return framesLeft_ > 0; }

  private:
    struct Thrown {
        Entity entity;
        Vec3 velocity;
    };

    static constexpr float radius = 25.0F; /* metres */
    static constexpr uint32_t flyFrames = 4;

    static Vec3 awayFrom(const Vec3 &center, const Entity &entity) {
        return (entity.position() - center).horizontal().normalized();
    }

    static void add(const Entity &entity) {
        constexpr float strongest = 24.0F; /* metres per second, right next to the player */
        constexpr float weakest = 8.0F;    /* at the edge */
        constexpr float upwards = 0.5F;
        if (entity.asPerson().vehicle()) {
            return; /* they fly with it */
        }
        const float share = entity.distanceTo(center_) / radius;
        const float speed = strongest - ((strongest - weakest) * (share < 1.0F ? share : 1.0F));
        Vec3 velocity = awayFrom(center_, entity) * speed;
        velocity.z = speed * upwards;
        thrown_.add({.entity = entity, .velocity = velocity});
    }

    static inline Vec3 center_;
    static inline FixedList<Thrown, 48> thrown_;
    uint32_t framesLeft_ = 0;
};

/* Lifts the player up and slams them down, which throws everything around away. */
class Smash {
  public:
    void start() {
        const Player player = Player::current();
        if (player.vehicle()) {
            showProblem("Get out of the vehicle first.");
        } else if (!isRunning()) {
            player_ = player;
            player.setFrozen(true);
            lifted_ = 0.0F;
            step_ = Step::Lift;
        }
    }

    [[nodiscard]] bool isRunning() const { return step_ != Step::None || shockwave_.isRunning(); }

    void update(const Player &player) {
        shockwave_.update();
        if (step_ == Step::None) {
            return;
        }
        if (player != player_ || !player.isAlive()) {
            player_.setFrozen(false);
            step_ = Step::None;
            return;
        }
        bracePlayer();
        if (step_ == Step::Lift) {
            lift(player);
        } else if (step_ == Step::Slam) {
            slam(player);
        } else {
            stand();
        }
    }

  private:
    enum class Step : uint8_t { None, Lift, Slam, Stand };

    void lift(const Player &player) {
        constexpr float height = 12.0F; /* metres */
        constexpr float speed = 25.0F;  /* metres per second */
        const float distance = speed * frameSeconds();
        lifted_ += distance;
        if (lifted_ > height || !player.moveBy({.z = distance})) {
            step_ = Step::Slam;
        }
    }

    void slam(const Player &player) {
        constexpr float speed = 60.0F;
        const float distance = speed * frameSeconds();
        Vec3 place = player.position();
        float floor = 0.0F;
        if (!findFloor(player, distance + feet, floor)) {
            place.z -= distance;
            player.setPosition(place);
            return;
        }
        step_ = Step::Stand;
        standing_ = 0.0F;
        place.z = floor + feet;
        player.setPosition(place);
        player.setFrozen(false);
        player.setVelocity({});
        place.z = floor;
        showImpact(place);
        shockwave_.start(player.position());
    }

    /* Until the game has ended the fall. */
    void stand() {
        constexpr float seconds = 1.0F;
        standing_ += frameSeconds();
        if (standing_ >= seconds) {
            step_ = Step::None;
        }
    }

    /* What stops them within this distance: the ground, a roof or the water. */
    static bool findFloor(const Player &player, float reach, float &floor) {
        const Vec3 from = player.position();
        const Vec3 to = from - Vec3{.z = reach};
        RayEnd end;
        if (!castRay(from, to, RayKind::Solid, player, end)) {
            floor = from.z - feet; /* nobody knows, so they stop here */
            return true;
        }
        const bool isWater = surfaceBelow(from, floor) && floor >= to.z && floor <= from.z;
        if (end.hit && (!isWater || end.position.z > floor)) {
            floor = end.position.z;
        }
        return end.hit || isWater;
    }

    /* An explosion that hurts nobody, a little above the ground so that all of it shows. */
    static void showImpact(const Vec3 &floor) {
        constexpr Vec3 up = {.z = 0.3F};
        explodeByNobodyAt(floor + up, ExplosionKind::Grenade, 0.0F);
    }

    Player player_;
    Shockwave shockwave_;
    Step step_ = Step::None;
    float lifted_ = 0.0F;
    float standing_ = 0.0F; /* seconds */
};

Smash smash;

/* --- Psychokinesis --------------------------------------------------------------------------- */

bool psychokinesis;
FixedList<Entity, 8> floating;

void lift(const Entity &vehicle) {
    if (!floating.has(vehicle)) {
        floating.add(vehicle);
    }
}

void floatAround(const Player &player) {
    constexpr uint32_t searchFrames = 60;
    constexpr float radius = 20.0F; /* metres */
    constexpr float distance = 9.0F;
    constexpr float height = 3.0F;
    constexpr float followSpeed = 3.0F; /* for each metre it is off */
    constexpr float turnSpeed = 0.5F;   /* radians per second */
    static float turn;
    if (frameNumber() % searchFrames == 0) {
        eachNear(EntityKind::Vehicle, radius, lift);
    }
    turn = withinTurn(turn + (turnSpeed * frameSeconds()));
    const Vec3 center = player.position();
    for (int32_t i = floating.size() - 1; i >= 0; i--) {
        if (!floating[i]) {
            floating.remove(i);
        }
    }
    for (int32_t i = 0; i < floating.size(); i++) {
        const float angle = turn + (fullTurn * static_cast<float>(i) / static_cast<float>(floating.size()));
        const Vec3 place = center + Vec3{.x = cos(angle) * distance, .y = sin(angle) * distance, .z = height};
        floating[i].setVelocity((place - floating[i].position()) * followSpeed);
    }
}

void throwAll() {
    constexpr float speed = 45.0F; /* metres per second */
    constexpr Vec3 upwards = {.z = 3.0F};
    if (floating.isEmpty()) {
        showProblem("No vehicles float around you.");
    }
    for (const Entity &vehicle : floating) {
        vehicle.setVelocity((cameraForward() * speed) + upwards);
    }
    floating.clear();
    psychokinesis = false;
}

/* --- Walking under water --------------------------------------------------------------------- */

bool walksUnderWater;
bool sinksFast;
bool isOnSeaFloor;
bool hasAir;
bool wasUnderWater;

bool isDiver() {
    return walksUnderWater && !sinksFast;
}

/* The game's own dive takes the player down, with air for as long as they want, and they steer with the left stick. At
 * the bottom they walk, as nobody can swim still there. */
void dive(const Player &player) {
    constexpr float floorBelow = 2.0F;  /* metres; the game ends a dive a little above the bottom */
    constexpr float stepBelow = 4.0F;   /* a ledge they may walk off */
    constexpr float extended = 1000.0F; /* seconds */
    const float height = player.height();
    if (isOnSeaFloor) {
        isOnSeaFloor = height < stepBelow;
    } else if (menu::natives::pedSwimming.call<bool>(player)) {
        menu::natives::pedMaxBreath.call(player, extended);
        hasAir = true;
        menu::natives::controlPress.call(0, textKeyOf("input_dive"), 1.0F);
        isOnSeaFloor = height < floorBelow;
    }
}

void endDive(const Player &player) {
    constexpr float normal = -1.0F;
    isOnSeaFloor = false;
    if (hasAir && player) {
        menu::natives::pedMaxBreath.call(player, normal);
        hasAir = false;
    }
}

bool isWalkingUnderWater() {
    return walksUnderWater && (sinksFast || isOnSeaFloor);
}

/* The game then sees the player as on land. It is set every frame, as the game works on the same byte. Who walks on the
 * water needs it too, or would swim in every wave. */
void walkUnderWater(const Player &player) {
    const bool walks = isWalkingUnderWater() || isAboveWater;
    if (player && (walks || wasUnderWater)) {
        setWaterFlag(waterOf(player), Water::isIgnored, walks);
        wasUnderWater = walks;
    }
}

/* The game plays it only for a player who is in the water, but turns everything else down for a camera that is. */
SoundLoop underWaterSound({.set = textKeyOf("underwater_sounds"), .sound = 0x88ab7c5c});

void updateUnderWaterSound() {
    auto *const isCameraUnderWater = menu::addresses::cameraUnderWater.function<bool()>();
    underWaterSound.setOn(isWalkingUnderWater() && isCameraUnderWater && isCameraUnderWater());
}

/* --- The page -------------------------------------------------------------------------------- */

void frame() {
    const Player player = Player::current();
    if (walkOn != 0 || carpet || ground.isThere() || board.prop().handle()) {
        walk(player);
    }
    smash.update(player);
    if (isDiver() && player) {
        dive(player);
    } else {
        endDive(player);
    }
    walkUnderWater(player);
    if (psychokinesis) {
        floatAround(player);
    } else {
        floating.clear();
    }
}

constexpr auto floorNeeds = listOf<propNeeds, Entity::removeNeeds, natives::entityMove, natives::entityFreeze,
                                   natives::entityVisible, menu::natives::entityCollision>;
constexpr const OffsetId *floatNeeds = needs<nearbyNeeds, natives::entitySetVelocity>;

constexpr Item walkOnWaterItems[] = {
    Choice("Walk on", walkOn, walkNames)
        .needs(needs<floorNeeds, menu::natives::calmWaterHeight, menu::addresses::entityWater, values::entityId>)
        .about("You walk on the water, or in the air at the height where you are now"),
    Toggle("Magic carpet", carpet)
        .needs(needs<floorNeeds, Entity::turnNeeds>)
        .about("You stand on a surfboard and walk through the air"),
    Toggle("Walk under water", walksUnderWater)
        .needs(needs<menu::natives::pedSwimming, menu::natives::pedMaxBreath, menu::natives::controlPress,
                     natives::entityHeight, menu::addresses::entityWater, values::entityId>)
        .about("You dive to the bottom and walk there; you do not run out of air"),
    Toggle("Sink fast under water", sinksFast)
        .partOf(walksUnderWater)
        .needs(needs<menu::addresses::entityWater, values::entityId>)
        .about("You drop to the bottom as if there were no water"),
};

constexpr Item floatingCarItems[] = {
    Action("Smash", [] { smash.start(); })
        .needs(needs<Entity::moveNeeds, Entity::velocityNeeds, Entity::wakeNeeds, nearbyNeeds, braceNeeds,
                     natives::entityFreeze, natives::explosion, natives::surfaceHeight>)
        .about("You rise, crash down and throw away everything within 25 m; on foot only"),
    Toggle("Vehicles float around me", psychokinesis)
        .foundBy("psychokinesis cars")
        .needs(floatNeeds)
        .about("Up to 8 vehicles within 20 m circle above the ground around you"),
    Action("Throw the floating vehicles", throwAll)
        .partOf(psychokinesis)
        .needs(floatNeeds)
        .about("Throws them to where you look and switches the row above off"),
};

} // namespace

const Feature flightFeature = {
    .init = [] { wasUnderWater = true; }, /* it may still be on from the last time */
    .background = updateUnderWaterSound,
    .frame = frame,
    .stop = [] { return !smash.isRunning() && !underWaterSound.isOn(); },
};

const Rows walkOnWaterRows = walkOnWaterItems;
const Rows floatingCarRows = floatingCarItems;
