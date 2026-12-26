#include "player/moves.hpp"

#include "common/common.hpp"

using namespace ol;

/* More ways to get around on foot. Most of it comes from OpenLeonidaMenu (MIT). */

namespace {

int32_t airJumps;
bool airDash;
int32_t dashSpeed; /* metres per second */
bool throughWalls;
bool wingsuit;
int32_t slowness;

constexpr const char *airJumpNames[] = {"Off", "Double", "Triple", nullptr};
constexpr const char *slowNames[] = {"Off", "x0.75", "x0.5", "x0.25", nullptr};
constexpr IntRange dashRange = {.min = 5, .max = 60, .step = 5, .initial = 20};

/* Where the left stick points, seen from the camera. Nothing when it is let go. */
Vec3 flatStick() {
    constexpr int32_t still = 20;
    constexpr float most = 127.0F;
    const auto part = [](int32_t stick) {
        return stick > still || stick < -still ? static_cast<float>(stick) / most : 0.0F;
    };
    const Stick stick = padInput().leftStick;
    const Vec3 ahead = cameraForward().horizontal().normalized();
    const Vec3 right = {.x = ahead.y, .y = -ahead.x};
    return ((ahead * part(-stick.y)) + (right * part(stick.x))).horizontal().normalized();
}

/* Only where something is in the way; elsewhere the player walks as always. */
void walkThrough(const Player &player) {
    constexpr float reach = 0.6F; /* metres */
    constexpr float speed = 3.0F;
    const Vec3 direction = flatStick();
    if (direction.lengthSquared() > 0.0F && !player.canMoveBy(direction * reach)) {
        player.setPosition(player.position() + (direction * (speed * frameSeconds())));
    }
}

bool isJumping(const Player &player) {
    return menu::natives::pedJumping.call<bool>(player);
}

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
    constexpr float onGround = 1.3F; /* metres */
    constexpr float jumpSpeed = 6.0F;
    static Dash dash;
    static int32_t jumps;
    dash.update(player);
    if (!isJumping(player) && player.height() < onGround) {
        jumps = 0;
        dash.land();
        return;
    }
    if (jumps < airJumps && padInput().isPressed(buttons::cross) && !isMenuOpen()) {
        rise.start(jumpSpeed);
        jumps++;
    }
    if (airDash && !isMenuOpen() && padInput().isPressed(buttons::square)) {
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
        showHelp("Get out of the vehicle first.");
        return;
    }
    if (player.inventory().amountOf(ItemId::Parachute) <= 0) {
        player.inventory().giveItem(ItemId::Parachute);
    }
    Vec3 position = player.position();
    position.z = height;
    Player::teleport(position);
}

/* The game sets the normal speed again by itself, for example after a cutscene. */
void slowDown() {
    constexpr float speeds[] = {1.0F, 0.75F, 0.5F, 0.25F};
    constexpr uint32_t often = 30; /* frames */
    static int32_t applied;
    if (slowness != applied || (slowness != 0 && isEvery(often))) {
        menu::natives::timeScale.call(speeds[slowness]);
        applied = slowness;
    }
}

constexpr Setting settings[] = {
    {"moves_air_jumps", airJumps, airJumpNames, 0},
    {"moves_air_dash", airDash, false},
    {"moves_dash_speed", dashSpeed, dashRange},
    {"moves_wingsuit", wingsuit, false},
};

constexpr const OffsetId *airNeeds = needs<menu::natives::pedJumping, Entity::moveNeeds, natives::entityHeight>;

constexpr Item items[] = {
    Section("In the air"),
    Choice("Jump again in the air", airJumps, airJumpNames).about("Press Cross while you jump.").needs(airNeeds),
    Toggle("Dash in the air", airDash)
        .about("Press Square while you jump. Goes where the left stick points, once in each jump.")
        .needs(airNeeds),
    Number("Dash speed", dashSpeed, dashRange, " m/s").needs(airNeeds),
    Toggle("Glide", wingsuit)
        .icon(icons::plane)
        .about("When you fall, you glide to where the camera looks. Look down to dive.")
        .needs(needs<Entity::velocityNeeds, natives::entityHeight>),
    Action("Drop from the sky", dropFromSky)
        .about("Puts you 1200 m up, with a parachute if you have none.")
        .needs(needs<Player::teleportNeeds, Inventory::itemNeeds>),
    Section("On the ground"),
    Toggle("Walk through walls", throughWalls)
        .about("Walk against a wall to go through it.")
        .needs(needs<Entity::moveNeeds>),
    Section("Time"),
    Choice("Slow motion", slowness, slowNames).about("For the whole game.").needs(needs<menu::natives::timeScale>),
};

} // namespace

namespace moves {

void update(const Player &player) {
    if (Player::isTeleporting()) {
        return;
    }
    rise.update(player);
    if (throughWalls) {
        walkThrough(player);
    }
    if (wingsuit) {
        glide(player);
    }
    if (airJumps != 0 || airDash) {
        moveInAir(player);
    }
}

void stop() {
    slowness = 0;
    airJumps = 0;
}

} // namespace moves

const Feature movesFeature = {.settings = settings, .frame = slowDown};

const Page movesPage = {.title = "More moves", .items = items};
