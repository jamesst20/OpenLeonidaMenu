#include "weapon/no_limits.hpp"
#include "weapon/weapon.hpp"

#include "common/bullet.hpp"
#include "common/lowest_is.hpp"
#include "common/screen_box.hpp"
#include "common/topple.hpp"
#include "self/self.hpp"
#include "weapon/aim_targets.hpp"
#include "weapon/carried.hpp"
#include "weapon/recoil.hpp"

using namespace ol;

namespace {

enum class Help : uint8_t { Assist, LockOn };

bool isOn;
int32_t help; /* a Help */
int32_t strength;
int32_t smoothness;
bool goesToNext;
bool isSilent;
int32_t silentShot;
int32_t field; /* how far from the crosshair a target may be */

constexpr const char *helpNames[] = {"Assist", "Lock on", nullptr};
constexpr IntRange strengthRange = {.min = 1, .max = 10, .step = 1, .initial = 5};

constexpr const char *silentNames[] = {"Hit", "Knock down", nullptr};
constexpr int32_t knocksDown = 1;
constexpr const char *fieldNames[] = {"Everywhere", "5 degrees", "10 degrees", "20 degrees", "45 degrees", nullptr};
constexpr float fieldAngles[] = {pi, 5.0F * degree, 10.0F * degree, 20.0F * degree, 45.0F * degree};
static_assert(count(fieldNames) == count(fieldAngles) + 1, "one name for each angle");

/* How much of the way to go in a frame, so that it takes as long at any frame rate. */
float partOf(float perSecond, float seconds) {
    const float x = perSecond * seconds;
    return 1.0F - (1.0F / (1.0F + x + (x * x * 0.5F))); /* near enough to 1 - e^-x */
}

float pitchOf(const Vec3 &direction) {
    return headingOf(-direction.z, direction.horizontalLength());
}

/* Turns the camera from where it looks now. In a frame with this the game does not turn it with the stick. */
void turnCamera(const Gaze &gaze, const Turn &turn) {
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    const Vec3 body = vehicle ? vehicle.forward() : player.forward();
    const float heading = withinTurn(gaze.heading() + turn.left - headingOf(body.x, body.y));
    menu::natives::cameraAim.call(heading > pi ? heading - fullTurn : heading, gaze.pitch() + turn.up - pitchOf(body));
}

/* The right stick. */
struct Push {
    static constexpr float rest = 15.0F; /* of 128; it is never quite in the middle */

    Turn way;            /* one long */
    float length = 0.0F; /* up to 128 */

    static Push now() {
        const Stick stick = padInput().rightStick;
        const Turn way = {.left = -static_cast<float>(stick.x), .up = -static_cast<float>(stick.y)};
        const float length = way.size();
        return length > 0.0F ? Push{.way = {.left = way.left / length, .up = way.up / length}, .length = length}
                             : Push{};
    }
};

/* --- Assist: a gentle pull while the stick rests, and a slower stick near a target ----------- */

class Assist {
  public:
    void stop() { *this = {}; }

    void run(TargetList &targets, const Gaze &gaze, float widest, float seconds) {
        const float cone = widest < pullAngle ? widest : pullAngle;
        targets.update(gaze, cone, seconds);
        const Target *target = targets.best(cone);
        targets.follow(target ? target->person : Person());

        const bool isPushed = Push::now().length > Push::rest;
        calm_ = isPushed ? 0.0F : clamp(calm_ + (seconds / calmSeconds), 0.0F, 1.0F);
        if (!target) {
            return;
        }
        const float reach = cone + target->halfWidth();
        const float nearness = clamp(1.0F - (target->angle / reach), 0.0F, 1.0F);
        const float power = static_cast<float>(strength) / static_cast<float>(strengthRange.max);
        if (isPushed) {
            slowRightStick(1.0F - (mostFriction * power * nearness));
        } else if (target->angle > nearEnough) {
            const float speed = fastest * power * calm_ * (farthestPart + ((1.0F - farthestPart) * nearness));
            pull(gaze, *target, speed * seconds, seconds);
        }
    }

  private:
    static constexpr float pullAngle = 6.0F * degree; /* how far from the crosshair it helps */
    static constexpr float fastest = 60.0F * degree;  /* for each second, at full strength */
    static constexpr float farthestPart = 0.3F;       /* of that speed for who is far from the crosshair */
    static constexpr float settling = 10.0F;          /* the last bit takes about a third of a second */
    static constexpr float mostFriction = 0.3F; /* what the stick loses at full strength; slow turns lose twice that */
    static constexpr float calmSeconds = 0.4F;  /* until the pull is back after the stick was used */
    static constexpr float nearEnough = 0.05F * degree;

    static void pull(const Gaze &gaze, const Target &target, float most, float seconds) {
        const float wanted = target.angle * partOf(settling, seconds);
        const float part = (wanted < most ? wanted : most) / target.angle;
        turnCamera(gaze, {.left = target.turn.left * part, .up = target.turn.up * part});
    }

    float calm_ = 1.0F; /* from 0 to 1 */
};

/* --- Lock on: the camera stays on one target, and the stick chooses which -------------------- */

/* One push of the stick is one step, and holding it gives another one now and then. */
class Flick {
  public:
    bool update(const Push &push, float seconds) {
        constexpr float pushed = 70.0F; /* of 128 */
        constexpr float released = 35.0F;
        constexpr float repeatSeconds = 0.4F;
        if (push.length < released) {
            state_ = Ready;
        } else if (state_ == Ready && push.length > pushed) {
            state_ = Held;
            held_ = 0.0F;
            return true;
        } else if (state_ == Held) {
            held_ += seconds;
            if (held_ >= repeatSeconds && push.length > pushed) {
                held_ = 0.0F;
                return true;
            }
        }
        return false;
    }

  private:
    enum State : uint8_t { Waiting, Ready, Held };

    State state_ = Waiting; /* a stick that is already pushed at the start does not count */
    float held_ = 0.0F;
};

class LockOn {
  public:
    void stop() { *this = {}; }

    void run(TargetList &targets, const Gaze &gaze, float widest, float seconds) {
        targets.update(gaze, widest > flickAngle ? widest : flickAngle, seconds);
        const Push push = Push::now();
        const bool isFlicked = flick_.update(push, seconds);
        Target *target = isLocked_ ? targets.followed() : nullptr;
        if (isLocked_ && (!target || !target->isVisible())) {
            choosesNext_ = goesToNext || person_.isAlive();
            isLocked_ = false;
            pause_ = pauseSeconds;
            target = nullptr;
            targets.follow({});
        }
        pause_ -= seconds;
        if (isFlicked) {
            const Turn start = target ? target->turn : Turn{};
            if (Target *next = targets.nextTo(start, push.way, gaze)) {
                target = next;
                lock(targets, *next);
            }
        } else if (!isLocked_ && choosesNext_ && pause_ <= 0.0F) {
            target = targets.best(widest);
            if (target) {
                lock(targets, *target);
            }
        }
        if (target) {
            slowRightStick(0.0F);
            follow(gaze, *target, seconds);
        }
    }

  private:
    static constexpr float flickAngle = 35.0F * degree; /* about what the screen shows to each side */
    static constexpr float pauseSeconds = 0.25F;        /* before it goes to the next one */
    static constexpr float turning = 36.0F;             /* of the way for each second, divided by the smoothness */
    static constexpr float stiffer = 6.0F;              /* times as much for each second on the same target */
    static constexpr float stiffest = 45.0F;

    void lock(TargetList &targets, const Target &target) {
        targets.follow(target.person);
        person_ = target.person;
        isLocked_ = true;
        lockedFor_ = 0.0F;
    }

    /* Turns softly at first, and then stays close to somebody who runs. */
    void follow(const Gaze &gaze, const Target &target, float seconds) {
        lockedFor_ += seconds;
        float part = 1.0F;
        if (smoothness > 0) {
            const float speed = turning / static_cast<float>(smoothness) * (1.0F + (stiffer * lockedFor_));
            part = partOf(speed < stiffest ? speed : stiffest, seconds);
        }
        turnCamera(gaze, {.left = target.turn.left * part, .up = target.turn.up * part});
        mark(target);
    }

    static void mark(const Target &target) {
        constexpr float size = 12.0F;
        constexpr uint32_t red = 0xff3030;
        ScreenPoint place;
        if (findPoint(target.point, place)) {
            drawDot(place, size, red);
        }
    }

    Flick flick_;
    Person person_;
    bool isLocked_ = false;
    bool choosesNext_ = true; /* by itself, without a flick */
    float pause_ = 0.0F;
    float lockedFor_ = 0.0F;
};

TargetList targets;
Assist assist;
LockOn lockOn;

Topple topple;

/* Every shot also hits the target, wherever the gun points. The bullet starts close to it, so nothing is in the way. */
void shootSilently() {
    constexpr int32_t damage = 50;
    constexpr float before = 1.0F; /* metres */
    constexpr float beyond = 0.5F;
    if (!isPlayerShooting()) {
        return;
    }
    const Weapon weapon = Player::current().inventory().currentWeapon();
    static TargetList around;
    const Gaze gaze = Gaze::now();
    const Target *target = isGun(weapon) ? around.findNow(gaze, fieldAngles[field]) : nullptr;
    if (target && silentShot == knocksDown) {
        bracePlayer();
        topple.start(target->person);
    } else if (target) {
        const Vec3 way = (target->point - gaze.place()).normalized();
        takeProtection(target->person);
        fireBullet(target->point - (way * before), target->point + (way * beyond), weapon, damage);
    }
}

/* L2 is the brake for who drives. */
bool isAiming() {
    const Player player = Player::current();
    const bool isDriving = player.vehicle() && menu::natives::pedSeat.call<int32_t>(player) == seats::driver;
    return padInput().isHeld(buttons::l2) && player.isAlive() && !isDriving;
}

void letGo() {
    targets.clear();
    assist.stop();
    lockOn.stop();
}

/* Turns to the best target at once. */
void snap(const Gaze &gaze) {
    targets.update(gaze, fieldAngles[field], frameSeconds());
    if (const Target *target = targets.best(fieldAngles[field])) {
        targets.follow(target->person);
        turnCamera(gaze, target->turn);
    }
}

void frame() {
    constexpr uint32_t snapFrames = 6;
    static uint32_t heldFrames;
    if (isSilent) {
        shootSilently();
    }
    topple.update();
    if (!(isOn || aimSnap) || !isAiming()) {
        heldFrames = 0;
        letGo();
        return;
    }
    const Gaze gaze = Gaze::now();
    heldFrames++;
    if (aimSnap && heldFrames <= snapFrames) {
        snap(gaze);
    } else if (isOn && help == static_cast<int32_t>(Help::LockOn)) {
        lockOn.run(targets, gaze, fieldAngles[field], frameSeconds());
    } else if (isOn) {
        assist.run(targets, gaze, fieldAngles[field], frameSeconds());
    }
}

constexpr IntRange reachRange = {.min = 10, .max = 150, .step = 10, .initial = 80};
constexpr IntRange smoothRange = {.min = 0, .max = 9, .step = 1, .initial = 3};

constexpr Setting settings[] = {
    {"aimbot", isOn, false},
    {"aimbot_help", help, helpNames, 0},
    {"aimbot_strength", strength, strengthRange},
    {"aimbot_next", goesToNext, true},
    {"silent_aim", isSilent, false},
    {"silent_aim_shot", silentShot, silentNames, 0},
    {"aimbot_at", targetRules.part, aimPartNames, 0},
    {"aimbot_animals", targetRules.animals, false},
    {"aimbot_police", targetRules.police, true},
    {"aimbot_in_vehicles", targetRules.inVehicles, true},
    {"aimbot_enemies_only", targetRules.enemiesOnly, false},
    {"aimbot_field", field, fieldNames, 3},
    {"aimbot_distance", targetRules.reach, reachRange},
    {"aimbot_smoothness", smoothness, smoothRange},
};

bool locksOn() {
    return isOn && help == static_cast<int32_t>(Help::LockOn);
}

bool needsTarget() {
    return isOn || isSilent;
}

constexpr Item items[] = {
    Toggle("Aimbot", isOn).needs(needs<aimbotNeeds>).about("Helps you aim at people while you hold L2"),
    Choice("Aim help", help, helpNames)
        .partOf(isOn)
        .needs(needs<aimbotNeeds>)
        .about("Assist pulls gently; Lock on stays on one target until the right stick picks another"),
    Number("Assist strength", strength, strengthRange)
        .partOf([] { return isOn && help == static_cast<int32_t>(Help::Assist); })
        .needs(needs<aimbotNeeds>)
        .about("How hard Assist pulls, and how much it slows the right stick near a target"),
    Number("Lock on softness", smoothness, smoothRange)
        .shows(lowestIs<"At once">)
        .partOf(locksOn)
        .needs(needs<aimbotNeeds>)
        .about("Higher turns more slowly to a new target"),
    Toggle("Lock on to the next after a kill", goesToNext)
        .partOf(locksOn)
        .needs(needs<aimbotNeeds>)
        .about("When off, push the right stick to choose the next one"),
    Section("Silent aim"),
    Toggle("Silent aim", isSilent)
        .needs(needs<targetNeeds, shotNeeds, bulletNeeds>)
        .about("Every shot also hits the target closest to the crosshair"),
    Choice("Silent shots", silentShot, silentNames)
        .partOf(isSilent)
        .needs(needs<targetNeeds, shotNeeds, Topple::needs>)
        .about("Hit does damage, Knock down only makes the target fall"),
    Section("Targets"),
    Choice("Aim at", targetRules.part, aimPartNames)
        .partOf(needsTarget)
        .about("The part of the body that the shots go for"),
    Choice("Area around the crosshair", field, fieldNames)
        .partOf(needsTarget)
        .withoutPosition()
        .about("How far from the crosshair a target may be; Assist never looks further than 6 degrees"),
    Number("Max distance", targetRules.reach, reachRange, " m")
        .partOf(needsTarget)
        .about("Whoever is further away is no target"),
    Toggle("Enemies only", targetRules.enemiesOnly).partOf(needsTarget).about("Only people who attack you"),
    Toggle("Target police", targetRules.police).partOf(needsTarget).about("Police officers are targets too"),
    Toggle("Target people in vehicles", targetRules.inVehicles)
        .partOf(needsTarget)
        .about("Drivers and passengers are targets too"),
    Toggle("Target animals", targetRules.animals).partOf(needsTarget).about("Animals are targets too"),
};

constexpr Item steadyAimItems[] = {
    Toggle("No recoil", noRecoil).needs(needs<recoilNeeds>).about("Shots do not move your aim"),
    Toggle("No sway", noSway).needs(needs<shakeNeeds>).about("Your aim does not move by itself"),
};

} // namespace

bool aimSnap;

const Feature aimbotFeature = {
    .settings = settings,
    .init =
        [] {
            topple.forget();
            letGo();
        },
    .frame = frame,
};

const Page aimbotPage = {.title = "Aimbot", .items = items};

const Rows steadyAimRows = steadyAimItems;
