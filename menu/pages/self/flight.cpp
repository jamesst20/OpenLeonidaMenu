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

constexpr float feet = 1.0F; /* metres below the middle of the player */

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

/* What the player walks on: two objects that nobody sees. They take turns, as the player would move along with the
 * one under their feet. */
class Floor {
  public:
    bool isReady(const Vec3 &position) { return halves_[0].isReady(position) && halves_[1].isReady(position); }

    /* Puts the other one under the feet when they get too far from the middle of this one. */
    void follow(const Vec3 &to) {
        constexpr float step = 0.8F; /* metres */
        constexpr float heightStep = 0.15F;
        const Vec3 off = topOf(halves_[under_].prop()) - to;
        if (off.horizontalLength() > step || off.z > heightStep || off.z < -heightStep) {
            under_ = 1 - under_;
            const Entity &prop = halves_[under_].prop();
            prop.setPosition(prop.position() + to - topOf(prop));
        }
    }

    void remove() {
        for (LateProp &half : halves_) {
            half.remove();
        }
    }

    [[nodiscard]] bool isThere() const { return halves_[0].prop().handle() || halves_[1].prop().handle(); }

  private:
    static void hide(const Entity &prop) { prop.setVisible(false); }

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

    LateProp halves_[2] = {LateProp(shippingContainer, hide), LateProp(shippingContainer, hide)};
    int32_t under_ = 0;
};

void letThrough(const Entity &prop) {
    menu::natives::entityCollision.call(prop, false, 0, 1);
}

Floor ground;
LateProp board(surfboard, letThrough, true); /* what the magic carpet looks like */

/* It lies on its back, so its own up is the way it points. */
void moveBoard(Vec3 to) {
    if (const Bounds bounds = propBounds(board.prop())) {
        const Vec3 right = board.prop().right();
        const float middle = (bounds.min.z + bounds.max.z) / 2.0F;
        to += {.x = -right.y * middle, .y = right.x * middle, .z = -bounds.max.y};
        board.prop().setPosition(to);
    }
}

/* Finds the height to walk at. Returns false when the player walks as always. */
bool walkLevel(const Player &player, float &level) {
    constexpr float carpetRise = 1.0F; /* so that the board is not in the ground */
    static bool wasInAir;
    static float airLevel;
    const bool isInAir = carpet || walkOn == onAir;
    if (!player || player.vehicle() || (!isInAir && walkOn != onWater)) {
        wasInAir = false;
        return false;
    }
    const Vec3 position = player.position();
    if (!isInAir) {
        wasInAir = false;
        return surfaceBelow(position, level);
    }
    if (!wasInAir) {
        airLevel = position.z - feet + (carpet ? carpetRise : 0.0F);
        wasInAir = true;
    }
    level = airLevel;
    return true;
}

void walk(const Player &player) {
    constexpr float swimming = 0.3F;       /* metres above the level */
    constexpr float preparedBelow = 10.0F; /* where the objects wait */
    float level = 0.0F;
    if (!walkLevel(player, level)) {
        ground.remove();
        board.remove();
        return;
    }
    Vec3 position = player.position();
    const Vec3 below = {.x = position.x, .y = position.y, .z = level};
    const Vec3 waiting = {.x = position.x, .y = position.y, .z = level - preparedBelow};
    const bool isReady = ground.isReady(waiting);
    if (isReady) {
        ground.follow(below);
    }
    if (!carpet) {
        board.remove();
    } else if (isReady && board.isReady(waiting)) {
        moveBoard(below);
    }
    if (position.z < level + (isReady ? swimming : feet)) {
        position.z = level + feet;
        player.setVelocity({});
        player.setPosition(position);
    }
}

/* --- Smash ----------------------------------------------------------------------------------- */

/* Lifts the player up and slams them down, which throws everything around away. */
class Smash {
  public:
    void start() {
        const Player player = Player::current();
        if (player.vehicle()) {
            showProblem("Get out of the vehicle first.");
        } else if (step_ == Step::None) {
            player.setFrozen(true);
            lifted_ = 0.0F;
            step_ = Step::Lift;
        }
    }

    [[nodiscard]] bool isRunning() const { return step_ != Step::None; }

    void update(const Player &player) {
        if (step_ == Step::Lift) {
            lift(player);
        } else if (step_ == Step::Slam) {
            slam(player);
        }
    }

  private:
    enum class Step : uint8_t { None, Lift, Slam };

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
        constexpr float radius = 25.0F;
        if (player.moveBy({.z = -speed * frameSeconds()})) {
            return;
        }
        step_ = Step::None;
        player.setFrozen(false);
        player.setVelocity({});
        crater_ = player.position();
        eachNear(EntityKind::Vehicle, radius, throwAway);
        eachNear(EntityKind::Person, radius, knockOver);
    }

    static void throwAway(const Entity &vehicle) {
        constexpr float speed = 14.0F;
        constexpr Vec3 upwards = {.z = speed / 2.0F};
        const Vec3 away = (vehicle.position() - crater_).horizontal().normalized();
        vehicle.setVelocity((away * speed) + upwards);
    }

    /* Not too close, or the player falls too. */
    static void knockOver(const Entity &person) {
        constexpr float nearest = 3.0F;
        if (person.distanceTo(crater_) > nearest) {
            knockOverAt(person.position());
        }
    }

    static inline Vec3 crater_;
    Step step_ = Step::None;
    float lifted_ = 0.0F;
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
        showProblem("No cars float around you.");
    }
    for (const Entity &vehicle : floating) {
        vehicle.setVelocity((cameraForward() * speed) + upwards);
    }
    floating.clear();
    psychokinesis = false;
}

/* --- Sinking --------------------------------------------------------------------------------- */

bool sinking;
bool isOnSeaFloor;

/* Takes the player down with air for as long as they want. At the bottom they walk, as nobody can swim still there. */
void sink(const Player &player) {
    constexpr float floorBelow = 1.5F; /* metres */
    constexpr float stepBelow = 4.0F;  /* a ledge they may walk off */
    if (isOnSeaFloor) {
        isOnSeaFloor = player.height() < stepBelow;
        return;
    }
    constexpr float speed = 12.0F; /* metres per second */
    constexpr float breathSeconds = 1000.0F;
    if (menu::natives::pedSwimming.call<bool>(player)) {
        menu::natives::pedMaxBreath.call(player, breathSeconds);
        player.moveBy({.z = -speed * frameSeconds()});
        isOnSeaFloor = player.height() < floorBelow;
    }
}

/* --- Walking under water --------------------------------------------------------------------- */

bool walksUnderWater;
bool wasUnderWater;

bool isWalkingUnderWater() {
    return walksUnderWater || isOnSeaFloor;
}

/* The game then sees the player as on land. It is set every frame, as the game works on the same byte. */
void walkUnderWater(const Player &player) {
    const bool walks = isWalkingUnderWater();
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
    if (sinking && player) {
        sink(player);
    } else {
        isOnSeaFloor = false;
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
        .needs(needs<floorNeeds, natives::surfaceHeight>)
        .about("You walk on the water, or in the air at the height where you are now"),
    Toggle("Magic carpet (air + board)", carpet)
        .needs(needs<floorNeeds>)
        .about("You stand on a surfboard and walk through the air"),
    Toggle("Sink in water (infinite breath)", sinking)
        .needs(needs<Entity::moveNeeds, menu::natives::pedSwimming, menu::natives::pedMaxBreath, natives::entityHeight,
                     menu::addresses::entityWater, values::entityId>)
        .about("While you swim, you go down to the bottom and walk there; you do not run out of air"),
    Toggle("Walk under water", walksUnderWater)
        .needs(needs<menu::addresses::entityWater, values::entityId>)
        .about("You walk on the bottom as if there were no water"),
};

constexpr Item floatingCarItems[] = {
    Action("Smash (lift, then slam)", [] { smash.start(); })
        .needs(needs<Entity::moveNeeds, nearbyNeeds, natives::entityFreeze, natives::explosion>)
        .about("You rise, crash down and throw away everything within 25 m; on foot only"),
    Toggle("Psychokinesis (cars float round me)", psychokinesis)
        .needs(floatNeeds)
        .about("Up to 8 vehicles within 20 m float in a circle around you"),
    Action("Throw the floating cars", throwAll)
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
