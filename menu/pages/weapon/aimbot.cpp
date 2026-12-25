#include "weapon/no_limits.hpp"
#include "weapon/weapon.hpp"

#include "common/bullet.hpp"
#include "common/fight.hpp"
#include "common/topple.hpp"
#include "self/self.hpp"
#include "weapon/carried.hpp"
#include "weapon/recoil.hpp"

using namespace ol;

namespace {

bool isOn;
bool isSilent;
int32_t silentShot;
int32_t aimAt;
bool aimsAtAnimals;
bool aimsAtPolice;
bool aimsInVehicles;
bool enemiesOnly;
int32_t field; /* how far from the crosshair a target may be */
int32_t reach; /* metres */
int32_t smoothness;

constexpr const char *silentNames[] = {"Hit", "Knock down", nullptr};
constexpr int32_t knocksDown = 1;
constexpr const char *aimNames[] = {"Head", "Body", nullptr};
constexpr const char *fieldNames[] = {"Everywhere", "5 degrees", "10 degrees", "20 degrees", "45 degrees", nullptr};
constexpr float fieldAngles[] = {pi, 5.0F * degree, 10.0F * degree, 20.0F * degree, 45.0F * degree};
static_assert(count(fieldNames) == count(fieldAngles) + 1, "one name for each angle");

Vec3 aimPoint(const Person &person) {
    constexpr float headHeight = 0.62F; /* above the middle of a person, in metres */
    Vec3 point = person.position();     /* the middle, which also hits who crouches */
    if (aimAt == 0 && !person.isAnimal()) {
        point.z += headHeight;
    }
    return point;
}

bool isWanted(const Person &person) {
    const PersonGroup group = groupOf(person);
    return person.isAlive() && group != PersonGroup::Player && (aimsAtPolice || group != PersonGroup::Police) &&
           (aimsAtAnimals || !person.isAnimal()) && (aimsInVehicles || !person.vehicle()) &&
           (!enemiesOnly || isEnemy(person));
}

/* The one closest to the crosshair. */
class TargetSearch {
  public:
    static Person run() {
        camera_ = cameraPosition();
        facing_ = cameraForward();
        best_ = {};
        bestCosine_ = ol::cos(fieldAngles[field]);
        eachNear(EntityKind::Person, static_cast<float>(reach),
                 [](const Entity &entity) { consider(entity.asPerson()); });
        return best_;
    }

  private:
    static bool canSee(const Person &person, const Vec3 &point) {
        RayEnd end;
        return castRay(camera_, point, RayKind::Solid, Player::current(), end) &&
               (!end.hit || person.distanceTo(end.position) < 1.0F);
    }

    static void consider(const Person &person) {
        const Vec3 point = aimPoint(person);
        const float cosine = (point - camera_).normalized().dot(facing_);
        if (cosine > bestCosine_ && isWanted(person) && canSee(person, point)) {
            best_ = person;
            bestCosine_ = cosine;
        }
    }

    static inline Vec3 camera_;
    static inline Vec3 facing_;
    static inline Person best_;
    static inline float bestCosine_ = 0.0F;
};

/* An angle between minus and plus half a turn. */
float withinHalfTurn(float angle) {
    const float turned = withinTurn(angle);
    return turned > pi ? turned - fullTurn : turned;
}

float pitchOf(const Vec3 &direction) {
    return headingOf(-direction.z, direction.horizontalLength());
}

/* Turns the camera towards a place. `part` is how much of the way, up to 1. */
void turnTo(const Vec3 &point, float part) {
    const Vec3 now = cameraForward();
    const Vec3 way = point - cameraPosition();
    const float heading = headingOf(now.x, now.y);
    const float pitch = pitchOf(now);
    const float toHeading = withinHalfTurn(headingOf(way.x, way.y) - heading);
    const float toPitch = pitchOf(way) - pitch;
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    const Vec3 body = vehicle ? vehicle.forward() : player.forward();
    menu::natives::cameraAim.call(withinHalfTurn(heading + (toHeading * part) - headingOf(body.x, body.y)),
                                  pitch + (toPitch * part));
}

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
    const Person target = isGun(weapon) ? TargetSearch::run() : Person();
    if (target && silentShot == knocksDown) {
        bracePlayer();
        topple.start(target);
    } else if (target) {
        const Vec3 point = aimPoint(target);
        const Vec3 way = (point - cameraPosition()).normalized();
        takeProtection(target);
        fireBullet(point - (way * before), point + (way * beyond), weapon, damage);
    }
}

void frame() {
    if (isSilent) {
        shootSilently();
    }
    topple.update();
    constexpr uint32_t snapFrames = 6;
    static Person target;
    static uint32_t heldFrames;
    if (!(isOn || aimSnap) || !padInput().isHeld(buttons::l2)) {
        target = {};
        heldFrames = 0;
        return;
    }
    heldFrames++;
    const bool isSnapping = aimSnap && heldFrames <= snapFrames;
    if (!isOn && !isSnapping) {
        return;
    }
    if (!target.isAlive()) {
        target = TargetSearch::run();
    }
    if (target) {
        turnTo(aimPoint(target), isSnapping ? 1.0F : 1.0F - (static_cast<float>(smoothness) * 0.1F));
    }
}

constexpr IntRange reachRange = {.min = 10, .max = 150, .step = 10, .initial = 80};
constexpr IntRange smoothRange = {.min = 0, .max = 9, .step = 1, .initial = 3};

constexpr Setting settings[] = {
    {"aimbot", isOn, false},
    {"silent_aim", isSilent, false},
    {"silent_aim_shot", silentShot, silentNames, 0},
    {"aimbot_at", aimAt, aimNames, 0},
    {"aimbot_animals", aimsAtAnimals, false},
    {"aimbot_police", aimsAtPolice, true},
    {"aimbot_in_vehicles", aimsInVehicles, true},
    {"aimbot_enemies_only", enemiesOnly, false},
    {"aimbot_field", field, fieldNames, 3},
    {"aimbot_distance", reach, reachRange},
    {"aimbot_smoothness", smoothness, smoothRange},
};

constexpr Item items[] = {
    Toggle("Aimbot (hold L2)", isOn).needs(needs<aimbotNeeds>),
    Toggle("Silent aim (shots find the target)", isSilent).needs(needs<targetNeeds, shotNeeds, bulletNeeds>),
    Choice("Silent shots", silentShot, silentNames).needs(needs<targetNeeds, shotNeeds, Topple::needs>),
    Choice("Aim at", aimAt, aimNames),
    Section("Targets"),
    Toggle("Target animals", aimsAtAnimals),
    Toggle("Target police", aimsAtPolice),
    Toggle("Target people in vehicles", aimsInVehicles),
    Toggle("Enemies only", enemiesOnly),
    Choice("Aim FOV (from crosshair)", field, fieldNames).withoutPosition(),
    Number("Max distance (m)", reach, reachRange),
    Section("Lock"),
    Number("Smoothness (0 = snap)", smoothness, smoothRange),
    Section("Recoil"),
    Toggle("No recoil", noRecoil).needs(needs<recoilNeeds>),
    Toggle("No sway", noSway).needs(needs<shakeNeeds>),
};

} // namespace

bool aimSnap;

const Feature aimbotFeature = {.settings = settings, .init = [] { topple.forget(); }, .frame = frame};

const Page aimbotPage = {.title = "Aimbot", .items = items};
