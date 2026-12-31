#include "common/standstill.hpp"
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

/* Keeps the player where they are, with the vehicle they are in. On foot this only works while the game sees nobody
 * push the left stick, as a frozen player can still walk. */
class PlayerHold {
  public:
    /* Call it in every frame: the player may become another one, or get into a vehicle. */
    void update(const Player &player) {
        const Vehicle vehicle = player.vehicle();
        freeze_.update(vehicle ? Entity() : Entity(player));
        if (vehicle != vehicle_) {
            letVehicleGo();
            vehicle_ = vehicle;
            speed_ = vehicle.velocity();
            isOnRails_ = vehicle && isTrain(vehicle);
        }
        if (Player::isTeleporting()) {
            forgetSpeed();
        }
        if (vehicle && !isOnRails_) {
            standstill_.hold(vehicle);
        }
    }

    void end() {
        freeze_.update(Entity());
        letVehicleGo();
    }

    /* For when the way that the vehicle went means nothing any more, such as after a teleport. */
    void forgetSpeed() { speed_ = {}; }

  private:
    static bool isTrain(const Vehicle &vehicle) {
        const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(vehicle.model()));
        return info && info->kind == VehicleKind::Train;
    }

    /* It goes on as fast as it was, or an aircraft would fall. */
    void letVehicleGo() {
        if (vehicle_ && !isOnRails_) {
            vehicle_.setVelocity(speed_);
        }
        standstill_.end();
        vehicle_ = {};
    }

    static constexpr bool always = true;

    EntitySwitch freeze_{always, [](const Entity &player, bool on) { player.setFrozen(on); }};
    Standstill standstill_;
    Vehicle vehicle_;
    Vec3 speed_;
    bool isOnRails_ = false; /* the game moves these by itself */
};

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
        } else if (shown_ == View::TopDown) {
            hover();
        } else if (shown_ == View::Orbit) {
            circle();
        } else if (shown_ == View::Wardrobe) {
            admire();
        }
    }

    /* The player is somewhere else now. */
    void forgetSpeed() { hold_.forgetSpeed(); }

    void changeHeight() const {
        if (shown_ == View::TopDown) {
            camera_.attachAbove(Player::current(), static_cast<float>(height));
        }
    }

  private:
    /* It starts where the normal camera is. */
    void open(View wanted) {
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
            showProblem("The game has no camera for this right now.");
            return;
        }
        shown_ = wanted;
        camera_.setPosition(place_);
        if (wanted == View::TopDown) {
            camera_.attachAbove(player, static_cast<float>(height));
            camera_.setRotation(down, yaw_);
        } else if (wanted == View::Orbit) {
            camera_.lookAt(player, lookHeight);
        } else if (wanted == View::Wardrobe) {
            yaw_ = freeSideOf(player);
            zoom_ = 0.0F;
        }
        camera_.show();
    }

    /* The game shows its own idle camera when nobody touches the controller for half a minute. */
    void stayAwake() const {
        constexpr uint32_t every = 300; /* frames */
        constexpr int8_t some = 60;
        const bool isAbove = shown_ == View::TopDown; /* which would turn with it */
        const Stick aBit = isAbove ? Stick{.y = some} : Stick{.x = some};
        const Stick back = isAbove ? Stick{.y = -some} : Stick{.x = -some};
        const uint32_t frame = frameNumber() % every;
        if (frame < 2) {
            pretendRightStick(frame == 0 ? aBit : back);
        }
    }

    void close() {
        if (shown_ == View::None) {
            return;
        }
        camera_.destroy();
        natives::focusClear.call();
        hold_.end();
        shown_ = View::None;
    }

    void fly() {
        constexpr float speed = 12.0F; /* metres per second */
        constexpr float fast = 6.0F;
        constexpr float turnSpeed = 120.0F * degree; /* per second */
        constexpr float steepest = 85.0F * degree;
        const Input &input = takeController();
        hold_.update(Player::current());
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
            hold_.forgetSpeed();
            close();
            Player::teleport(place_);
        }
    }

    /* The game walks the player by where its own camera looks, also while this one is shown. So that way is up here
     * too, or the stick would send them elsewhere. It turns with the right stick, and behind a vehicle. */
    void hover() {
        constexpr float quickness = 15.0F; /* per second: a shaking camera does not shake the view */
        float heading = 0.0F;
        if (!headingOfGameCamera(heading)) {
            return;
        }
        const float left = withinTurn(heading - yaw_ + (fullTurn / 2)) - (fullTurn / 2);
        yaw_ = withinTurn(yaw_ + (left * clamp(quickness * frameSeconds(), 0.0F, 1.0F)));
        camera_.setRotation(down, yaw_);
    }

    /* Returns false when there is none, or when it looks straight up or down. */
    static bool headingOfGameCamera(float &out) {
        constexpr size_t forwardField = sizeof(Vec3); /* in its view, after what is to the right */
        constexpr float least = 0.1F;
        constexpr float most = 1.1F;
        const uintptr_t camera = memory::readPointer(menu::addresses::gameCamera.get());
        if (camera == 0) {
            return false;
        }
        const auto forward = memory::read<Vec3>(camera + menu::values::gameCameraView.get() + forwardField);
        const float length = forward.horizontal().length();
        if (length > least && length < most) {
            out = headingOf(forward.x, forward.y);
            return true;
        }
        return false;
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
        const Input &input = takeController();
        hold_.update(Player::current());
        yaw_ = withinTurn(yaw_ + (tilt(input.rightStick.x) * turnSpeed * frameSeconds()));
        zoom_ = clamp(zoom_ - (tilt(input.rightStick.y) * frameSeconds()), 0.0F, 1.0F);

        const Player player = Player::current();
        const float wanted = farthest + ((nearest - farthest) * zoom_);
        const float radius = clamp(roomBehindCamera(player, yaw_), nearest, wanted);
        const float height = faceHeight * zoom_;
        camera_.setPosition(player.position() + (sideOf(yaw_) * radius) + Vec3{.z = height});
        camera_.lookAt(player, height);
    }

    static constexpr float down = -89.0F * degree;
    static constexpr float farthest = 2.6F; /* metres from the player in the wardrobe */
    static constexpr float nearest = 0.7F;

    ScriptCamera camera_;
    Vec3 place_;
    float pitch_ = 0.0F;
    float yaw_ = 0.0F;
    float zoom_ = 0.0F; /* 0 to 1 */
    PlayerHold hold_;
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
        views.forgetSpeed();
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

constexpr Item cameraItems[] = {
    Toggle("Free camera", freeCam)
        .foundBy("cam noclip")
        .onChange(chooseView)
        .needs(needs<cameraNeeds, menu::natives::cameraSetRotation, natives::sceneFocus, Player::teleportNeeds,
                     Standstill::needed>)
        .about("Left stick moves, right stick turns, R1 up, L1 down, L3 fast; Square takes you there"),
    Toggle("Top-down camera", topDown)
        .onChange(chooseView)
        .needs(needs<cameraNeeds, menu::natives::cameraSetRotation, menu::natives::cameraAttach,
                     menu::addresses::gameCamera, menu::values::gameCameraView>)
        .about("Looks at you from straight above; the right stick turns the view"),
    Number("Top-down height", height, heightRange, " m")
        .partOf(topDown)
        .onChange([] { views.changeHeight(); })
        .about("How high above you the camera is"),
    Toggle("Orbit camera", orbit)
        .foundBy("cam")
        .onChange(chooseView)
        .needs(needs<cameraNeeds, menu::natives::cameraLookAt>)
        .about("The camera goes around you in a circle"),
    Number("Orbit distance", distance, distanceRange, " m").partOf(orbit).about("How far from you the camera is"),
    Number("Orbit speed", turnSpeed, speedRange)
        .partOf(orbit)
        .about("How many degrees it turns in a second; less than 0 turns the other way"),
    Toggle("Invert up and down", isInverted).partOf(freeCam).about("In the free camera, the right stick down looks up"),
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

const Rows cameraRows = cameraItems;
