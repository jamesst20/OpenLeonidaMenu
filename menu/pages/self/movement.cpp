#include "self/self.hpp"

using namespace ol;

namespace {

bool superJump;
int32_t jumpHeight; /* metres */
bool superRun;
int32_t runSpeed;
bool noClip;
int32_t noClipSpeed;
int32_t airJumps;
bool airDash;
int32_t dashSpeed; /* metres per second */
bool throughWalls;
bool wingsuit;

constexpr const char *runNames[] = {"x2", "x3", "x4", "x5", nullptr};
constexpr const char *noClipNames[] = {"Slow", "Normal", "Fast", "Very fast", "Max", nullptr};
constexpr float noClipSpeeds[] = {2.0F, 8.0F, 25.0F, 60.0F, 150.0F};
static_assert(count(noClipNames) == count(noClipSpeeds) + 1, "one name for each speed");
constexpr const char *airJumpNames[] = {"Off", "Double", "Triple", nullptr};

/* --- On foot --------------------------------------------------------------------------------- */

/* Between -1 and 1. */
float tilt(int32_t stick) {
    constexpr int32_t deadZone = 20;
    constexpr float most = 127.0F;
    return stick > deadZone || stick < -deadZone ? static_cast<float>(stick) / most : 0.0F;
}

Vec3 flatStick() {
    return stickDirection().horizontal().normalized();
}

/* Adds to what the animation does. */
void runFaster(const Player &player) {
    constexpr float fasterThanWalking = 3.0F; /* metres per second */
    const Vec3 velocity = player.velocity();
    if (velocity.horizontalLength() >= fasterThanWalking) {
        player.moveBy(velocity * (static_cast<float>(runSpeed + 1) * frameSeconds()));
    }
}

/* Only where something is in the way; elsewhere the player walks as always. In a wall nothing holds the player, who
 * would be pushed back out otherwise. Many buildings are empty and have no floor, so this carries them until there is
 * ground again. */
class WallWalk {
  public:
    void update(const Player &player) {
        constexpr float reach = 0.6F; /* metres */
        constexpr float speed = 3.0F;
        constexpr float longest = 0.5F; /* seconds without anything in the way until the player is out */
        const Vec3 direction = flatStick();
        const bool isPushing = direction.lengthSquared() > 0.0F;
        if (isPushing && !player.canMoveBy(direction * reach)) {
            left_ = longest;
        }
        if (walker_ == player && isElsewhere(player)) {
            stop();
        }
        const bool isInside = !hasGround(player.position()) && (walker_ == player || hasLeftWorld(player));
        wasOnGround_ = hasGround(player.position());
        if (!isInside && (!isPushing || left_ <= 0.0F)) {
            stop();
            return;
        }
        left_ -= frameSeconds();
        if (walker_ != player) {
            stop();
            walker_ = player;
            setSolid(false);
            level_ = player.position().z;
        }
        Vec3 place = player.position() + (direction * (speed * frameSeconds()));
        place.z = level_;
        if (hasGround(place)) {
            constexpr float middle = 1.0F; /* of a person, above the ground */
            place.z = ground_ + middle;
            level_ = place.z;
        }
        player.setPosition(place);
    }

    void stop() {
        if (walker_.handle()) {
            setSolid(true);
            walker_ = {};
        }
    }

  private:
    void setSolid(bool solid) const { menu::natives::entityCollision.call(walker_, solid, 0, 1); }

    /* Such as after a teleport. */
    [[nodiscard]] bool isElsewhere(const Player &player) const {
        constexpr float held = 3.0F; /* metres */
        const float height = player.position().z - level_;
        return height > held || height < -held;
    }

    /* Some buildings can be entered without a wall. Only there is nothing at all below. */
    [[nodiscard]] bool hasLeftWorld(const Player &player) const {
        float height = 0.0F;
        return wasOnGround_ && !surfaceBelow(player.position(), height);
    }

    /* A hole or a cliff is no ground to walk on. */
    bool hasGround(const Vec3 &place) {
        constexpr float near = 2.0F; /* metres */
        return surfaceBelow(place, ground_) && place.z - ground_ < near;
    }

    Entity walker_;
    float left_ = 0.0F;
    float level_ = 0.0F;  /* the player's height */
    float ground_ = 0.0F; /* below the player */
    bool wasOnGround_ = false;
};

WallWalk wallWalk;

/* --- In the air ------------------------------------------------------------------------------ */

bool isJumping(const Player &player) {
    return menu::natives::pedJumping.call<bool>(player);
}

bool isInAir(const Player &player) {
    constexpr float onGround = 1.3F; /* metres */
    return isJumping(player) || player.height() >= onGround;
}

/* The control scheme decides which of the two jumps, so this looks at what the player jumped with. */
class JumpButton {
  public:
    void update(const Player &player) {
        constexpr uint32_t mostFrames = 20; /* from the press to the jump */
        for (Press &press : presses_) {
            if (padInput().isPressed(press.button)) {
                press.frame = frameNumber();
                press.isKnown = true;
            }
        }
        const bool jumping = isJumping(player);
        if (jumping && !wasJumping_) {
            const auto isRecent = [](const Press &press) {
                return press.isKnown && frameNumber() - press.frame <= mostFrames;
            };
            const bool withCross = isRecent(presses_[0]);
            const bool withSquare = isRecent(presses_[1]);
            if (withCross != withSquare) {
                isSquare_ = withSquare;
            }
        }
        wasJumping_ = jumping;
    }

    [[nodiscard]] uint32_t jump() const { return isSquare_ ? buttons::square : buttons::cross; }
    [[nodiscard]] uint32_t other() const { return isSquare_ ? buttons::cross : buttons::square; }

  private:
    struct Press {
        uint32_t button = 0;
        uint32_t frame = 0;
        bool isKnown = false;
    };

    Press presses_[2] = {{.button = buttons::cross}, {.button = buttons::square}};
    bool isSquare_ = false;
    bool wasJumping_ = false;
};

/* The jump's animation decides the speed, so this carries the player up. They fall by themselves. */
class Rise {
  public:
    void start(float speed) { speed_ = speed; }

    void update(const Player &player) {
        if (speed_ > 0.0F) {
            const float seconds = frameSeconds();
            speed_ = player.moveBy({.z = speed_ * seconds}) ? speed_ - (gravity * seconds) : 0.0F;
        }
    }

  private:
    float speed_ = 0.0F; /* metres per second */
};

Rise rise;

/* Carries a jump forward for as long as it lasts, or until something is in the way. */
class Leap {
  public:
    void start(const Vec3 &direction, float seconds) {
        direction_ = direction;
        secondsLeft_ = direction.lengthSquared() > 0.0F ? seconds : 0.0F;
    }

    void update(const Player &player) {
        constexpr float speed = 14.0F; /* metres per second */
        if (secondsLeft_ <= 0.0F) {
            return;
        }
        bracePlayer(); /* they would fall over when they land this fast */
        const bool goesOn = isInAir(player) && player.moveBy(direction_ * (speed * frameSeconds()));
        secondsLeft_ = goesOn ? secondsLeft_ - frameSeconds() : 0.0F;
    }

  private:
    Vec3 direction_;
    float secondsLeft_ = 0.0F;
};

Leap leap;

void jumpHigher(const Player &player) {
    static bool wasJumping;
    const bool jumping = isJumping(player);
    if (jumping && !wasJumping) {
        const float speed = __builtin_sqrtf(2.0F * gravity * static_cast<float>(jumpHeight));
        rise.start(speed);
        if (hulk) {
            leap.start(flatStick(), 2.0F * speed / gravity); /* up and down again */
        }
    }
    wasJumping = jumping;
}

/* One dash for each jump. */
class Dash {
  public:
    void start(const Player &player) {
        constexpr float seconds = 0.4F;
        if (isUsed_) {
            return;
        }
        const Vec3 stick = flatStick();
        direction_ = stick.lengthSquared() > 0.0F ? stick : player.forward().horizontal();
        secondsLeft_ = seconds;
        isUsed_ = true;
    }

    void update(const Player &player) {
        if (secondsLeft_ > 0.0F) {
            const float distance = static_cast<float>(dashSpeed) * frameSeconds();
            secondsLeft_ = player.moveBy(direction_ * distance) ? secondsLeft_ - frameSeconds() : 0.0F;
        }
    }

    void land() { isUsed_ = false; }

  private:
    Vec3 direction_;
    float secondsLeft_ = 0.0F;
    bool isUsed_ = false;
};

void moveInAir(const Player &player) {
    constexpr float jumpSpeed = 6.0F;
    static JumpButton button;
    static Dash dash;
    static int32_t jumps;
    button.update(player);
    dash.update(player);
    if (!isInAir(player)) {
        jumps = 0;
        dash.land();
        return;
    }
    if (jumps < airJumps && padInput().isPressed(button.jump())) {
        rise.start(jumpSpeed);
        jumps++;
    }
    if (airDash && padInput().isPressed(button.other())) {
        dash.start(player);
    }
}

/* Turns a fall into a long glide towards where the camera looks. */
void glide(const Player &player) {
    constexpr float lowest = 5.0F; /* metres */
    constexpr float speed = 35.0F; /* metres per second */
    constexpr float sinkSpeed = 5.0F;
    constexpr float fallSpeed = 4.0F; /* it starts when they fall faster than this */
    static bool isGliding;
    const Vec3 camera = cameraForward();
    if (player.height() < lowest) {
        isGliding = false;
        return;
    }
    isGliding = isGliding || player.velocity().z < -fallSpeed;
    if (isGliding) {
        Vec3 velocity = camera.horizontal().normalized() * speed;
        velocity.z = (camera.z < 0.0F ? camera.z * speed : 0.0F) - sinkSpeed;
        player.setVelocity(velocity);
    }
}

void dropFromSky() {
    constexpr float height = 1200.0F; /* metres */
    const Player player = Player::current();
    if (player.vehicle()) {
        showProblem("Get out of the vehicle first.");
        return;
    }
    if (player.inventory().amountOf(ItemId::Parachute) <= 0) {
        player.inventory().giveItem(ItemId::Parachute);
    }
    Vec3 position = player.position();
    position.z = height;
    Player::teleport(position);
}

/* --- Flying ---------------------------------------------------------------------------------- */

/* Moves the player or their vehicle with the left stick, L1 and R1. */
class Flight {
  public:
    /* A ghost also goes through walls and the ground. */
    void update(const Entity &flying, float speed, bool isGhost) {
        constexpr float fast = 3.0F;
        if (flying != flying_) {
            land();
            flying.setFrozen(true);
            flying_ = flying;
            place_ = flying.position();
        }
        constexpr float held = 3.0F; /* metres; further away, something else moved it, such as a teleport */
        if (flying.position().distance(place_) > held) {
            place_ = flying.position();
        }
        hideButtons(buttons::l1 | buttons::r1 | buttons::l3); /* or the game opens its weapon wheel */
        const Input &input = padInput();
        Vec3 direction = stickDirection();
        direction.z += input.isHeld(buttons::r1) ? 1.0F : 0.0F;
        direction.z -= input.isHeld(buttons::l1) ? 1.0F : 0.0F;
        const Vec3 step = direction * (speed * (input.isHeld(buttons::l3) ? fast : 1.0F) * frameSeconds());
        if (isGhost || flying.canMoveBy(step)) {
            place_ += step;
        }
        flying.setPosition(place_);
    }

    void land() {
        if (flying_.handle()) {
            flying_.setFrozen(false);
            flying_ = {};
        }
    }

  private:
    Entity flying_;
    Vec3 place_;
};

/* Returns whether the player flies. */
bool fly(const Player &player, const Vehicle &vehicle) {
    constexpr float supermanSpeed = 20.0F; /* metres per second */
    static Flight flight;
    if (noClip && player) {
        flight.update(vehicle ? Entity(vehicle) : Entity(player), noClipSpeeds[noClipSpeed], true);
        return true;
    }
    if (player && !vehicle && (superman || isJetpackFlying(player))) {
        flight.update(player, supermanSpeed, false);
        return true;
    }
    flight.land();
    return false;
}

void frame() {
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    if (fly(player, vehicle) || !player || vehicle) {
        wallWalk.stop();
        return;
    }
    if (superJump || hulk) {
        jumpHigher(player);
    }
    rise.update(player);
    leap.update(player);
    if (superRun && !menu::natives::pedSwimming.call<bool>(player)) {
        runFaster(player);
    }
    if (throughWalls) {
        wallWalk.update(player);
    } else {
        wallWalk.stop();
    }
    if (wingsuit) {
        glide(player);
    }
    if (airJumps != 0 || airDash) {
        moveInAir(player);
    }
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr IntRange heightRange = {.min = 1, .max = 10, .step = 1, .initial = 3};
constexpr IntRange dashRange = {.min = 5, .max = 60, .step = 5, .initial = 20};

constexpr Setting settings[] = {
    {"super_jump", superJump, false},
    {"jump_height", jumpHeight, heightRange},
    {"super_run", superRun, false},
    {"run_speed", runSpeed, runNames, 0},
    {"no_clip_speed", noClipSpeed, noClipNames, 1},
    {"air_jumps", airJumps, airJumpNames, 0},
    {"air_dash", airDash, false},
    {"dash_speed", dashSpeed, dashRange},
    {"wingsuit", wingsuit, false},
};

constexpr const OffsetId *runNeeds = needs<Entity::moveNeeds>;
constexpr const OffsetId *jumpNeeds = needs<menu::natives::pedJumping, Entity::moveNeeds>;
constexpr const OffsetId *airNeeds = needs<menu::natives::pedJumping, Entity::moveNeeds, natives::entityHeight>;
constexpr const OffsetId *noClipNeeds = needs<natives::entityFreeze, natives::entityMove, addresses::cameraForward>;

constexpr Item runJumpItems[] = {
    Toggle("Super run", superRun).needs(runNeeds).about("You run faster; walking and swimming stay the same"),
    Choice("Run speed", runSpeed, runNames)
        .partOf(superRun)
        .withoutPosition()
        .needs(runNeeds)
        .about("How much faster you run"),
    Toggle("Super jump", superJump).needs(jumpNeeds).about("You jump much higher"),
    Number("Jump height", jumpHeight, heightRange, " m").partOf(superJump).needs(jumpNeeds).about("How high you jump"),
    Choice("Multi jump", airJumps, airJumpNames)
        .needs(airNeeds)
        .about("Press the jump button again while you are in the air"),
    Toggle("Air dash", airDash)
        .needs(airNeeds)
        .about("Square in the air shoots you where the left stick points; Cross if you jump with Square"),
    Number("Dash speed", dashSpeed, dashRange, " m/s")
        .partOf(airDash)
        .needs(airNeeds)
        .about("How fast the air dash is"),
};

constexpr Item glideItems[] = {
    Toggle("Wingsuit glide", wingsuit)
        .needs(needs<Entity::velocityNeeds, natives::entityHeight>)
        .about("When you fall, you glide to where the camera looks; look down to dive"),
    Action("Sky drop", dropFromSky)
        .needs(needs<Player::teleportNeeds, Inventory::itemNeeds>)
        .about("Puts you 1200 m up, with a parachute if you have none; on foot only"),
};

constexpr Item noClipItems[] = {
    Toggle("No clip", noClip)
        .foundBy("noclip walls")
        .needs(noClipNeeds)
        .about("Fly through everything, also in a vehicle: left stick, R1 up, L1 down, L3 fast"),
    Choice("No clip speed", noClipSpeed, noClipNames)
        .partOf(noClip)
        .needs(noClipNeeds)
        .about("How fast you fly without L3"),
    Toggle("Walk through walls", throughWalls)
        .needs(needs<Entity::moveNeeds, menu::natives::entityCollision, natives::surfaceHeight>)
        .about("Walk against a wall to go through it"),
};

} // namespace

bool superman;

Vec3 stickDirection() {
    const Stick stick = padInput().leftStick;
    const Vec3 forward = cameraForward();
    const Vec3 flat = forward.horizontal().normalized();
    const Vec3 right = {.x = flat.y, .y = -flat.x};
    return (forward * tilt(-stick.y)) + (right * tilt(stick.x));
}

const Feature movementFeature = {.settings = settings, .frame = frame};

const Rows runJumpRows = runJumpItems;
const Rows glideRows = glideItems;
const Rows noClipRows = noClipItems;
