#include "weapon/weapon.hpp"

#include "common/tasks.hpp"
#include "weapon/no_limits.hpp"

using namespace ol;

namespace {

bool teleportGun;
bool gravityGun;
bool canPull;
int32_t launchPower;
int32_t grabReach;

void teleport() {
    constexpr float reach = 300.0F; /* metres */
    constexpr Vec3 above = {.z = 1.0F};
    RayEnd end;
    if (isPlayerShooting() && !Player::isTeleporting() && cameraRay(reach, end) && end.hit) {
        Player::teleport(end.position + above);
    }
}

/* Holds something in front of the player, and throws it. */
class GravityGun {
  public:
    [[nodiscard]] bool isHolding() const { return static_cast<bool>(grabbed_.handle()); }

    void update() {
        if (!gravityGun || !padInput().isHeld(buttons::r2)) {
            letGo();
        } else if (grabbed_) {
            hold();
        } else {
            grab();
        }
    }

  private:
    static constexpr float firstDistance = 8.0F; /* metres */
    static constexpr float leastDistance = 4.0F;

    void grab() {
        RayEnd end;
        if (!Player::current().vehicle() && cameraRay(static_cast<float>(grabReach), end) && end.entity) {
            grabbed_ = end.entity;
            distance_ = firstDistance;
        }
    }

    void hold() {
        constexpr float pullSpeed = 12.0F;  /* metres per second */
        constexpr float followSpeed = 6.0F; /* for each metre it is off */
        const float step = pullSpeed * frameSeconds();
        if (canPull && padInput().isHeld(buttons::l1)) {
            distance_ = distance_ > leastDistance ? distance_ - step : leastDistance;
        } else if (canPull && padInput().isHeld(buttons::r1)) {
            distance_ += step;
        }
        const Vec3 place = cameraPosition() + (cameraForward() * distance_);
        grabbed_.setVelocity((place - grabbed_.position()) * followSpeed);
    }

    void letGo() {
        constexpr float speedStep = 5.0F;
        if (grabbed_) {
            grabbed_.push(cameraForward(), static_cast<float>(launchPower) * speedStep);
        }
        grabbed_ = {};
    }

    Entity grabbed_;
    float distance_ = 0.0F;
};

GravityGun gun;

void frame() {
    if (teleportGun) {
        teleport();
    }
    if (gravityGun || gun.isHolding()) {
        gun.update();
    }
}

constexpr IntRange powerRange = {.min = 1, .max = 20, .step = 1, .initial = 6};
constexpr IntRange reachRange = {.min = 20, .max = 300, .step = 10, .initial = 100};

constexpr Setting settings[] = {
    {"teleport_gun", teleportGun, false},  {"gravity_gun", gravityGun, false},
    {"gravity_gun_pull", canPull, true},   {"launch_power", launchPower, powerRange},
    {"grab_reach", grabReach, reachRange},
};

constexpr const OffsetId *punchNeeds =
    needs<menu::natives::pedCanRagdoll, nearbyNeeds, menu::natives::pedMeleeTarget, natives::entitySetVelocity,
          taskNeeds, natives::entityBone, menu::natives::entityBonePosition>;

constexpr Item noLimitItems[] = {
    Toggle("Shoot anywhere", shootAnywhere)
        .needs(needs<shootAnywhereNeeds>)
        .about("Lets you use weapons where the game forbids it"),
    Toggle("Hurt protected people", hurtProtected)
        .needs(needs<hurtProtectedNeeds>)
        .about("Also hurts people and vehicles that the game protects; aim at them first"),
};

constexpr Item shootThingsItems[] = {
    Toggle("Teleport gun", teleportGun)
        .needs(needs<shotNeeds, Player::teleportNeeds>)
        .about("Takes you to the place you shoot"),
    Toggle("Throw vehicles", shootVehicles)
        .foundBy("shoot cars")
        .needs(needs<shotNeeds, vehicleNeeds>)
        .about("Every shot also throws a random vehicle"),
    Choice("Throw people or animals", shootPeople, shootPeopleNames)
        .foundBy("shoot peds")
        .needs(needs<shotNeeds, personNeeds>)
        .about("Every shot also throws one of these"),
};

constexpr Item gravityGunItems[] = {
    Toggle("Gravity gun", gravityGun)
        .needs(needs<cameraRayNeeds, natives::entitySetVelocity, addresses::entityObject>)
        .about("Hold R2 to lift what you look at, and let go to throw it; on foot only"),
    Number("Launch power", launchPower, powerRange).partOf(gravityGun).about("How hard the gravity gun throws"),
    Number("Grab reach", grabReach, reachRange, " m")
        .partOf(gravityGun)
        .about("How far away the gravity gun can grab something"),
    Toggle("Pull closer or push away", canPull)
        .partOf(gravityGun)
        .about("L1 brings what you hold with the gravity gun closer, R1 moves it away"),
};

constexpr Item punchItems[] = {
    Toggle("Super punch", superPunch).needs(punchNeeds).about("Your punches send people and vehicles flying"),
    Number("Punch power", punchPower, punchRange)
        .partOf([] { return superPunch || explosivePunch; })
        .about("How far Super punch and Explosive punch throw"),
    Toggle("Explosive punch", explosivePunch).needs(punchNeeds).about("What you punch flies away and then explodes"),
    Toggle("One hit kill", deadlyPunch).needs(punchNeeds).about("Whoever you hit without a gun dies"),
};

} // namespace

const Feature funGunsFeature = {.settings = settings, .frame = frame};

const Rows noLimitRows = noLimitItems;
const Rows shootThingsRows = shootThingsItems;
const Rows gravityGunRows = gravityGunItems;
const Rows punchRows = punchItems;
