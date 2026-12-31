#include "weapon/weapon.hpp"

#include "common/entity_box.hpp"
#include "common/fight.hpp"
#include "common/melee.hpp"
#include "common/skeleton.hpp"
#include "self/self.hpp"
#include "weapon/carried.hpp"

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

/* The last one of its kind that was hit, on its way through the air. */
class Hit {
  public:
    void start(const Entity &entity, const Vec3 &direction) {
        constexpr float leastSpeed = 6.0F;
        constexpr float speedStep = 4.0F;
        constexpr float upwards = 0.2F;
        const float speed = leastSpeed + (static_cast<float>(punchPower) * speedStep);
        entity_ = entity;
        frame_ = frameNumber();
        velocity_ = direction * speed;
        velocity_.z = speed * upwards;
    }

    void update() {
        const uint32_t age = frameNumber() - frame_;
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

    /* Whether that one is still on its way. */
    [[nodiscard]] bool isFlying(const Entity &entity) const { return entity_ == entity; }

  private:
    Entity entity_;
    uint32_t frame_ = 0;
    Vec3 velocity_;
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
            hit.start(target_, directionTo(target_));
            bracePlayer();                 /* the push would knock them over as well */
            constexpr float before = 0.6F; /* metres; straight below them it would throw them up */
            knockOverAt(target_.position() - (directionTo(target_) * before));
        }
    }

    Person target_;
    int32_t health_ = 0;
    uint32_t seenAt_ = 0;
};

/* The hand or foot that is the farthest ahead, which is the one that hits. */
Vec3 strikingLimb(const Player &player) {
    constexpr uint32_t limbs[] = {
        textKeyOf("SKEL_L_Hand"),
        textKeyOf("SKEL_R_Hand"),
        textKeyOf("SKEL_L_Foot"),
        textKeyOf("SKEL_R_Foot"),
    };
    constexpr float reach = 0.6F; /* metres; for animals, which have other bones */
    const Vec3 middle = player.position();
    const Vec3 forward = player.forward();
    Vec3 limb = middle + (forward * reach);
    float farthest = 0.0F;
    for (const uint32_t name : limbs) {
        Vec3 place;
        if (!findBone(player, name, place)) {
            continue;
        }
        const float ahead = (place - middle).dot(forward);
        if (ahead > farthest) {
            farthest = ahead;
            limb = place;
        }
    }
    return limb;
}

/* The one that a hand or foot is in, or almost. */
Entity vehicleAt(const Vec3 &limb, bool withWeapon) {
    constexpr float farthest = 15.0F; /* metres; to the middle of a long bus */
    static Vec3 place;
    static Margin margin;
    static Entity found;
    place = limb;
    margin = {.aside = withWeapon ? 0.8F : 0.2F, .above = 0.6F}; /* fists go over the bonnet of a low car */
    found = {};
    eachNear(EntityKind::Vehicle, farthest, [](const Entity &vehicle) {
        if (!found && isWithin(vehicle, margin, place)) {
            found = vehicle;
        }
    });
    return found;
}

/* Follows each punch and kick of the player until it hits a vehicle or is over. */
class Blow {
  public:
    /* The vehicle that it hits in this frame, if any. */
    Entity update(const Player &player) {
        const melee::Move move = melee::moveOf(player.object());
        if (!move || !move.has(melee::strike)) {
            move_ = {};
            return {};
        }
        if (!move.goesOnFrom(move_)) {
            hits_ = melee::hitsOf(move.clip);
            isOver_ = !hits_;
        }
        move_ = move;
        const Weapon weapon = player.inventory().currentWeapon();
        if (isOver_ || move.phase < hits_.start || isGun(weapon)) {
            return {};
        }
        const Entity vehicle = vehicleAt(strikingLimb(player), weapon != Weapon::None);
        isOver_ = vehicle || move.phase >= hits_.end;
        return vehicle;
    }

  private:
    melee::Move move_;
    melee::HitWindow hits_;
    bool isOver_ = false;
};

Hit vehicleHit;
Hit personHit;
Blow blow;
Fight fight;

void strike(const Player &player) {
    if (isStrong()) {
        const Entity vehicle = blow.update(player);
        if (vehicle && !vehicleHit.isFlying(vehicle)) {
            vehicleHit.start(vehicle, player.forward().horizontal().normalized());
        }
    }
    if (isStrong() || deadlyPunch) {
        fight.update(personHit);
    }
}

void frame() {
    const Player player = Player::current();
    if (player && !player.vehicle()) {
        strike(player);
    }
    vehicleHit.update();
    personHit.update();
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
