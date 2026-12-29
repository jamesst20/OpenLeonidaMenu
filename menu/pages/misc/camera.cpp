#include "misc/misc.hpp"

using namespace ol;

namespace {

bool freeCam;
bool topDown;
bool isInverted; /* the free camera, up and down */
bool orbit;
int32_t height;    /* metres */
int32_t distance;  /* metres */
int32_t turnSpeed; /* degrees per second */

void endViews() {
    freeCam = topDown = orbit = wardrobeCam = false;
}

/* A camera of the game's scripts, which shows the world instead of the normal one. */
class ScriptCamera {
  public:
    /* Returns false when the game has none left. */
    bool create() {
        constexpr uint32_t scripted = 0x19286a9;
        if (!menu::natives::cameraCreate.isKnown()) {
            return false;
        }
        number_ = menu::natives::cameraCreate.call<int32_t>(scripted, 0);
        return number_ >= 0;
    }

    void show() const {
        menu::natives::cameraActivate.call(number_, true);
        render(true);
    }

    void destroy() const {
        render(false);
        menu::natives::cameraDestroy.call(number_, 1);
    }

    void setPosition(const Vec3 &position) const { menu::natives::cameraSetPosition.call(number_, position, 0); }

    void setRotation(float pitch, float yaw) const {
        constexpr int32_t turnOrder = 2;
        menu::natives::cameraSetRotation.call(number_, Vec3{.x = pitch, .z = yaw}, turnOrder, 0);
    }

    /* These follow the player by themselves. */
    void attachAbove(const Player &player, float above) const {
        menu::natives::cameraAttach.call(number_, player, Vec3{.z = above}, false);
    }
    void lookAt(const Player &player, float above) const {
        menu::natives::cameraLookAt.call(number_, player, Vec3{.z = above}, true);
    }

  private:
    static void render(bool on) { menu::natives::cameraRender.call(on, 0, 0, true, 0, 0); }

    int32_t number_ = 0;
};

/* Between -1 and 1. */
float tilt(int32_t stick) {
    constexpr int32_t deadZone = 12;
    constexpr float most = 127.0F;
    return stick > deadZone || stick < -deadZone ? static_cast<float>(stick) / most : 0.0F;
}

/* Shows one of the views at a time. */
class ViewChanger {
  public:
    enum class View : uint8_t { None, Free, TopDown, Orbit, Wardrobe };

    void update(View wanted) {
        if (wanted != shown_) {
            close();
            open(wanted);
        }
        if (shown_ != View::None) {
            stayAwake();
        }
        if (shown_ == View::Free) {
            fly();
        } else if (shown_ == View::Orbit) {
            circle();
        } else if (shown_ == View::Wardrobe) {
            admire();
        }
    }

    void changeHeight() const {
        if (shown_ == View::TopDown) {
            camera_.attachAbove(Player::current(), static_cast<float>(height));
        }
    }

  private:
    /* It starts where the normal camera is. */
    void open(View wanted) {
        constexpr float down = -89.0F * degree;
        constexpr float lookHeight = 0.5F; /* metres above the middle of the player */
        if (wanted == View::None) {
            return;
        }
        const Player player = Player::current();
        const Vec3 forward = cameraForward();
        place_ = cameraPosition();
        pitch_ = 0.0F;
        yaw_ = headingOf(forward.x, forward.y);
        if (!camera_.create()) {
            endViews();
            showHelp("The game has no camera for this right now.");
            return;
        }
        shown_ = wanted;
        camera_.setPosition(place_);
        if (wanted == View::TopDown) {
            camera_.attachAbove(player, static_cast<float>(height));
            camera_.setRotation(down, 0.0F);
        } else if (wanted == View::Orbit) {
            camera_.lookAt(player, lookHeight);
        } else if (wanted == View::Wardrobe) {
            yaw_ = freeSideOf(player);
            zoom_ = 0.0F;
            freeze(player);
        } else {
            freezeWithVehicle(player);
        }
        camera_.show();
    }

    /* The game shows its own idle camera when nobody touches the controller for half a minute. */
    static void stayAwake() {
        constexpr uint32_t every = 300; /* frames */
        constexpr Stick aBit = {.x = 60};
        constexpr Stick back = {.x = -60};
        const uint32_t frame = frameNumber() % every;
        if (frame < 2) {
            pretendRightStick(frame == 0 ? aBit : back);
        }
    }

    void freeze(const Entity &entity) {
        entity.setFrozen(true);
        frozen_ = entity;
    }

    void freezeWithVehicle(const Player &player) {
        constexpr float flying = 5.0F; /* metres above the ground */
        const Vehicle vehicle = player.vehicle();
        if (!vehicle.handle()) {
            freeze(player);
            return;
        }
        if (vehicle.height() > flying) {
            speed_ = vehicle.velocity();
        }
        freeze(vehicle);
    }

    void close() {
        if (shown_ == View::None) {
            return;
        }
        camera_.destroy();
        natives::focusClear.call();
        if (frozen_.handle()) {
            frozen_.setFrozen(false);
            if (speed_.length() > 0.0F) { /* or a plane would drop */
                frozen_.setVelocity(speed_);
            }
            frozen_ = {};
            speed_ = {};
        }
        shown_ = View::None;
    }

    void fly() {
        constexpr float speed = 12.0F; /* metres per second */
        constexpr float fast = 6.0F;
        constexpr float turnSpeed = 120.0F * degree; /* per second */
        constexpr float steepest = 85.0F * degree;
        /* All but Options, which opens the pause menu. */
        constexpr uint32_t playing = buttons::l3 | buttons::r3 | buttons::padUp | buttons::padRight | buttons::padDown |
                                     buttons::padLeft | buttons::l2 | buttons::r2 | buttons::l1 | buttons::r1 |
                                     buttons::triangle | buttons::circle | buttons::cross | buttons::square |
                                     buttons::touchpad;
        hideButtons(playing); /* or the player shoots, gets out of the car and so on */
        hideLeftStick();
        const Input &input = padInput();
        const float turn = turnSpeed * frameSeconds();
        const float upwards = tilt(input.rightStick.y) * (isInverted ? 1.0F : -1.0F);
        yaw_ = withinTurn(yaw_ - (tilt(input.rightStick.x) * turn));
        pitch_ = clamp(pitch_ + (upwards * turn), -steepest, steepest);

        const Vec3 forward = {.x = -sin(yaw_) * cos(pitch_), .y = cos(yaw_) * cos(pitch_), .z = sin(pitch_)};
        const Vec3 right = {.x = cos(yaw_), .y = sin(yaw_)};
        Vec3 direction = (forward * -tilt(input.leftStick.y)) + (right * tilt(input.leftStick.x));
        direction.z += input.isHeld(buttons::r1) ? 1.0F : 0.0F;
        direction.z -= input.isHeld(buttons::l1) ? 1.0F : 0.0F;
        place_ += direction * (speed * (input.isHeld(buttons::l3) ? fast : 1.0F) * frameSeconds());

        camera_.setPosition(place_);
        camera_.setRotation(pitch_, yaw_);
        /* The world is only loaded around the point the game thinks the player looks from. */
        natives::sceneFocus.call(place_, Vec3{});
        if (input.isPressed(buttons::square)) {
            freeCam = false;
            speed_ = {};
            close();
            Player::teleport(place_);
        }
    }

    void circle() {
        constexpr float above = 1.0F; /* metres above the middle of the player */
        const auto radius = static_cast<float>(distance);
        yaw_ = withinTurn(yaw_ + (static_cast<float>(turnSpeed) * degree * frameSeconds()));
        const Vec3 offset = {.x = cos(yaw_) * radius, .y = sin(yaw_) * radius, .z = above};
        camera_.setPosition(Player::current().position() + offset);
    }

    /* Metres from the middle of the player to a camera on this side, before something is in the way. */
    static float roomBehindCamera(const Player &player, float yaw) {
        constexpr float beforeWall = 0.2F;
        const Vec3 middle = player.position();
        RayEnd end;
        if (!castRay(middle, middle + (sideOf(yaw) * farthest), RayKind::World, player, end) || !end.hit) {
            return farthest;
        }
        return end.position.distance(middle) - beforeWall;
    }

    static Vec3 sideOf(float yaw) { return {.x = -sin(yaw), .y = cos(yaw)}; }

    /* The front of the player, or else the nearest side without a wall. */
    static float freeSideOf(const Player &player) {
        constexpr int32_t sides = 8;
        const Vec3 forward = player.forward();
        const float front = headingOf(forward.x, forward.y);
        for (int32_t i = 0; i < sides; i++) {
            const auto steps = static_cast<float>(i % 2 == 0 ? i / 2 : -(i + 1) / 2);
            const float yaw = withinTurn(front + (steps * (fullTurn / sides)));
            if (roomBehindCamera(player, yaw) >= farthest) {
                return yaw;
            }
        }
        return front;
    }

    /* From the whole body to only the face. */
    void admire() {
        constexpr float faceHeight = 0.65F;          /* metres above the middle of the player */
        constexpr float turnSpeed = 150.0F * degree; /* per second */
        const Input &input = padInput();
        yaw_ = withinTurn(yaw_ + (tilt(input.rightStick.x) * turnSpeed * frameSeconds()));
        zoom_ = clamp(zoom_ - (tilt(input.rightStick.y) * frameSeconds()), 0.0F, 1.0F);

        const Player player = Player::current();
        const float wanted = farthest + ((nearest - farthest) * zoom_);
        const float radius = clamp(roomBehindCamera(player, yaw_), nearest, wanted);
        const float height = faceHeight * zoom_;
        camera_.setPosition(player.position() + (sideOf(yaw_) * radius) + Vec3{.z = height});
        camera_.lookAt(player, height);
    }

    static constexpr float farthest = 2.6F; /* metres from the player in the wardrobe */
    static constexpr float nearest = 0.7F;

    ScriptCamera camera_;
    Vec3 place_;
    float pitch_ = 0.0F;
    float yaw_ = 0.0F;
    float zoom_ = 0.0F; /* 0 to 1 */
    Entity frozen_;     /* the player, or the vehicle they are in */
    Vec3 speed_;        /* of a vehicle in the air, before that */
    View shown_ = View::None;
};

ViewChanger views;

ViewChanger::View wantedView() {
    using enum ViewChanger::View;
    if (!Player::current()) {
        return None;
    }
    if (freeCam) {
        return Free;
    }
    if (topDown) {
        return TopDown;
    }
    if (wardrobeCam) {
        return Wardrobe;
    }
    return orbit ? Orbit : None;
}

bool wasInPlay; /* in the last frame */

/* A loading screen ends the views: after it, the player is another one and may be far from the place of the free
 * camera. This only switches them off. The next frame in play closes the camera, as there may be no script until then.
 */
void endAfterLoading() {
    if (!wasInPlay) {
        endViews();
    }
    wasInPlay = false;
}

void frame() {
    wasInPlay = true;
    views.update(wantedView());
}

constexpr IntRange heightRange = {.min = 5, .max = 200, .step = 5, .initial = 30};
constexpr IntRange distanceRange = {.min = 2, .max = 30, .step = 1, .initial = 5};
constexpr IntRange speedRange = {.min = -90, .max = 90, .step = 5, .initial = 30};

constexpr Setting settings[] = {
    {"free_cam_inverted", isInverted, false},
    {"top_down_height", height, heightRange},
    {"orbit_distance", distance, distanceRange},
    {"orbit_speed", turnSpeed, speedRange},
};

constexpr Item items[] = {
    Toggle("Free cam (Square: land there)", freeCam)
        .onChange(chooseView)
        .needs(needs<cameraNeeds, menu::natives::cameraSetRotation, natives::sceneFocus, natives::pedVehicle,
                     natives::entityHeight, Entity::velocityNeeds, Player::teleportNeeds>)
        .about("Left stick moves, right stick turns, R1 up, L1 down, L3 fast; you stay"),
    Toggle("Invert up and down", isInverted).about("In the free cam, the right stick down looks up"),
    Toggle("Top-down cam", topDown)
        .onChange(chooseView)
        .needs(needs<cameraNeeds, menu::natives::cameraSetRotation, menu::natives::cameraAttach>)
        .about("Looks at you from straight above"),
    Number("Top-down height (m)", height, heightRange).onChange([] { views.changeHeight(); }),
    Toggle("Orbit cam (360)", orbit)
        .onChange(chooseView)
        .needs(needs<cameraNeeds, menu::natives::cameraLookAt>)
        .about("The camera circles around you"),
    Number("Orbit distance (m)", distance, distanceRange),
    Number("Orbit speed (deg/s)", turnSpeed, speedRange).about("Less than 0 turns the other way"),
    wardrobeCamItem,
};

} // namespace

bool wardrobeCam;

void chooseView(const Item &item) {
    bool *const views[] = {&freeCam, &topDown, &orbit, &wardrobeCam};
    for (bool *view : views) {
        if (view != &item.toggle()) {
            *view = false;
        }
    }
}

const Feature cameraFeature = {.settings = settings, .background = endAfterLoading, .frame = frame};

const Page cameraPage = {.title = "Camera", .items = items};
