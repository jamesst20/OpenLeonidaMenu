#include "weapon/weapon.hpp"

#include "common/fight.hpp"
#include "self/self.hpp"

using namespace ol;

namespace {

constexpr uint32_t flyFrames = 4;
constexpr uint32_t blastFrames = 20;

/* Whether a punch sends its target away. */
bool isStrong() {
    return superPunch || explosivePunch || hulk;
}

Vec3 directionTo(const Entity &entity) {
    return (entity.position() - Player::current().position()).horizontal().normalized();
}

/* The last thing that was hit, on its way through the air. */
class Hit {
  public:
    void start(const Entity &entity) {
        constexpr float leastSpeed = 6.0F;
        constexpr float speedStep = 4.0F;
        constexpr float upwards = 0.35F;
        const float speed = leastSpeed + (static_cast<float>(punchPower) * speedStep);
        entity_ = entity;
        frame_ = frameNumber();
        velocity_ = directionTo(entity) * speed;
        velocity_.z = speed * upwards;
    }

    /* The push that throws someone would knock the player over as well. */
    void brace() { setBraced(true); }

    void update() {
        const uint32_t age = frameNumber() - frame_;
        if (isBraced_ && age >= blastFrames) {
            setBraced(false);
        }
        if (!entity_) {
            return;
        }
        /* For some frames, as the fall that starts in the first one slows people down. */
        if (age <= flyFrames) {
            entity_.setVelocity(velocity_);
        }
        if (age >= blastFrames) {
            if (explosivePunch) {
                explodeAt(entity_.position(), ExplosionKind::Rocket, 1.0F);
            }
            entity_ = {};
        }
    }

  private:
    void setBraced(bool on) {
        isBraced_ = on;
        menu::natives::pedCanRagdoll.call(Player::current(), !on && !noRagdoll);
    }

    Entity entity_;
    uint32_t frame_ = 0;
    Vec3 velocity_;
    bool isBraced_ = false;
};

/* Notices when a punch hurts the one the player fights. */
class Fight {
  public:
    void update(Hit &hit) {
        constexpr uint32_t rememberFrames = 30;
        const auto now = menu::natives::pedMeleeTarget.call<Person>(Player::current());
        if (now) {
            if (now != target_) {
                target_ = now;
                health_ = now.health();
            }
            seenAt_ = frameNumber();
        }
        if (!target_ || frameNumber() - seenAt_ > rememberFrames) {
            target_ = {};
            return;
        }
        const int32_t health = target_.health();
        if (health < health_) {
            land(hit);
        }
        health_ = health;
    }

  private:
    void land(Hit &hit) const {
        if (deadlyPunch) {
            killEntity(target_);
        }
        if (isStrong()) {
            hit.start(target_);
            hit.brace();
            knockOverAt(target_.position());
        }
    }

    Person target_;
    int32_t health_ = 0;
    uint32_t seenAt_ = 0;
};

Hit hit;
Fight fight;

Entity vehicleInFront() {
    constexpr float reach = 4.0F; /* metres */
    static Entity nearest;
    static float best;
    nearest = {};
    best = reach;
    eachNear(EntityKind::Vehicle, reach, [](const Entity &vehicle) {
        const Player player = Player::current();
        const float distance = vehicle.distanceTo(player);
        if (directionTo(vehicle).dot(player.forward()) > 0.0F && distance < best) {
            nearest = vehicle;
            best = distance;
        }
    });
    return nearest;
}

void frame() {
    const Player player = Player::current();
    hit.update();
    if (!player || player.vehicle()) {
        return;
    }
    if (isStrong() && padInput().isPressed(buttons::square)) {
        if (const Entity vehicle = vehicleInFront()) {
            hit.start(vehicle);
        }
    }
    if (isStrong() || deadlyPunch) {
        fight.update(hit);
    }
}

const Setting settings[] = {
    {"super_punch", superPunch, false},
    {"explosive_punch", explosivePunch, false},
    {"deadly_punch", deadlyPunch, false},
    {"punch_power", punchPower, punchRange},
};

} // namespace

bool superPunch;
bool explosivePunch;
bool deadlyPunch;
int32_t punchPower;
const IntRange punchRange = {.min = 1, .max = 10, .step = 1, .initial = 5};

const Feature punchFeature = {.settings = settings, .frame = frame};
