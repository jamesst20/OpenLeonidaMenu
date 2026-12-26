#include "weapons/aim_targets.hpp"

#include "common/fight.hpp"
#include "common/skeleton.hpp"

using namespace ol;

namespace {

constexpr float searchSeconds = 0.1F; /* between two searches */
constexpr float checkSeconds = 0.1F;  /* between two looks for walls at the same one */

float withinHalfTurn(float angle) {
    const float turned = withinTurn(angle);
    return turned > pi ? turned - fullTurn : turned;
}

bool isWanted(const Person &person) {
    if (!person.isAlive() || !person.isOut()) {
        return false;
    }
    const PersonGroup group = groupOf(person);
    return group != PersonGroup::Player && (targetRules.police || group != PersonGroup::Police) &&
           (targetRules.animals || !person.isAnimal()) && (targetRules.inVehicles || !person.vehicle()) &&
           (!targetRules.enemiesOnly || isEnemy(person));
}

/* With the real bones, so it also fits people who sit or crouch. */
Vec3 aimPoint(const Person &person) {
    constexpr uint32_t head = textKeyOf("SKEL_Head");
    constexpr uint32_t neck = textKeyOf("SKEL_Neck_1");
    constexpr uint32_t pelvis = textKeyOf("SKEL_Pelvis");
    constexpr Vec3 toMiddleOfHead = {.z = 0.08F}; /* metres; the bone is where the head turns */
    constexpr Vec3 toUsualHead = {.z = 0.62F};
    const bool wantsHead = targetRules.part == 0;
    const bool hasBones = natives::entityBone.isKnown() && menu::natives::entityBonePosition.isKnown();
    Vec3 upper;
    Vec3 lower;
    if (hasBones && wantsHead && findBone(person, head, upper)) {
        return upper + toMiddleOfHead;
    }
    if (hasBones && !wantsHead && findBone(person, neck, upper) && findBone(person, pelvis, lower)) {
        return (upper + lower) * 0.5F;
    }
    const Vec3 middle = objectPosition(person.object());
    return wantsHead && !person.isAnimal() ? middle + toUsualHead : middle;
}

bool canSee(const Vec3 &from, const Target &target) {
    constexpr float nearEnough = 1.0F; /* metres */
    RayEnd end;
    return castRay(from, target.point, RayKind::Solid, Player::current(), end) &&
           (!end.hit || target.point.distance(end.position) < nearEnough ||
            (end.entity && end.entity.handle() == target.person.vehicle().handle()));
}

bool facesPlayer(const Person &person) {
    constexpr float leastCosine = 0.85F;
    const Vec3 way = objectPosition(Player::current().object()) - objectPosition(person.object());
    return way.normalized().dot(person.forward()) > leastCosine;
}

/* The gun is beside the camera, so something may be in its way that the camera looks past. */
bool canGunReach(const Target &target) {
    constexpr Vec3 toShoulder = {.z = 0.5F};
    const Player player = Player::current();
    return player.vehicle() || canSee(objectPosition(player.object()) + toShoulder, target);
}

enum class Shot : uint8_t { FromTheGun, NearTheTarget };

void check(Target &target, const Gaze &gaze, Shot shot) {
    target.unchecked = 0.0F;
    if (canSee(gaze.place(), target) && (shot == Shot::NearTheTarget || canGunReach(target))) {
        target.unseen = 0.0F;
    }
}

/* The game's objects closest to the crosshair, the closest first. They cost no handles. */
class Crowd {
  public:
    struct One {
        uintptr_t object;
        float angle;
    };

    static List<const One> find(const Gaze &gaze, float widest) {
        gaze_ = gaze;
        widest_ = widest;
        found_.clear();
        eachObjectNear(EntityKind::Person, static_cast<float>(targetRules.reach), consider);
        return found_;
    }

  private:
    static void consider(uintptr_t object) {
        constexpr float halfHeight = 1.0F; /* metres; the head may be on the crosshair, not the middle */
        const Vec3 place = objectPosition(object);
        const float angle = gaze_.turnTo(place).size();
        if (angle > widest_ + (halfHeight / (place.distance(gaze_.place()) + halfHeight))) {
            return;
        }
        int32_t index = found_.size();
        while (index > 0 && found_[index - 1].angle > angle) {
            index--;
        }
        if (found_.isFull() && index < found_.size()) {
            found_.remove(found_.size() - 1);
        }
        found_.insert(index, {.object = object, .angle = angle});
    }

    static inline Gaze gaze_;
    static inline float widest_ = 0.0F;
    static inline FixedList<One, 32> found_;
};

} // namespace

TargetRules targetRules;
const char *const aimPartNames[] = {"Head", "Body", nullptr};

Gaze Gaze::now() {
    const Vec3 way = cameraForward();
    Gaze gaze;
    gaze.place_ = cameraPosition();
    gaze.heading_ = headingOf(way.x, way.y);
    gaze.pitch_ = headingOf(-way.z, way.horizontalLength());
    gaze.flatness_ = way.horizontalLength();
    return gaze;
}

Turn Gaze::turnTo(const Vec3 &point) const {
    const Vec3 way = point - place_;
    return {
        .left = withinHalfTurn(headingOf(way.x, way.y) - heading_),
        .up = headingOf(-way.z, way.horizontalLength()) - pitch_,
    };
}

void Target::aimFrom(const Gaze &gaze) {
    point = aimPoint(person);
    turn = gaze.turnTo(point);
    angle = gaze.onScreen(turn).size();
    distance = point.distance(gaze.place());
}

float Target::rank() const {
    constexpr float dangerousSeconds = 4.0F;
    constexpr float dangerousPart = 0.5F;
    constexpr float forEachMetre = 0.02F * degree;
    const bool isDangerous = isEnemy || quiet < dangerousSeconds;
    return (angle * (isDangerous ? dangerousPart : 1.0F)) + (distance * forEachMetre);
}

void TargetList::clear() {
    targets_.clear();
    untilSearch_ = 0.0F;
    followed_ = {};
}

void TargetList::update(const Gaze &gaze, float widest, float seconds) {
    constexpr int32_t checksPerFrame = 2;
    move(gaze, seconds);
    untilSearch_ -= seconds;
    if (untilSearch_ <= 0.0F) {
        untilSearch_ = searchSeconds;
        search(gaze, widest);
    }
    for (int32_t i = 0; i < checksPerFrame; i++) {
        if (Target *target = nextToCheck()) {
            check(*target, gaze, Shot::FromTheGun);
        }
    }
}

void TargetList::move(const Gaze &gaze, float seconds) {
    for (int32_t i = targets_.size() - 1; i >= 0; i--) {
        Target &target = targets_[i];
        if (!target.person.isAlive()) {
            targets_.remove(i);
            continue;
        }
        target.aimFrom(gaze);
        target.unchecked += seconds;
        target.unseen += seconds;
        target.quiet += seconds;
        const bool shoots = (menu::natives::pedShooting.call<uint32_t>(target.person) & 1U) != 0;
        if (shoots && facesPlayer(target.person)) {
            target.quiet = 0.0F;
        }
    }
}

/* Those who were in the list before keep what is known about them. */
void TargetList::search(const Gaze &gaze, float widest) {
    const FixedList<Target, most> before = targets_;
    targets_.clear();
    const auto add = [&](const Person &person) {
        if (targets_.isFull() || !isWanted(person)) {
            return;
        }
        Target target = {.person = person};
        for (const Target &known : before) {
            if (known.person == person) {
                target = known;
            }
        }
        target.isEnemy = isEnemy(person);
        target.aimFrom(gaze);
        targets_.add(target);
    };
    const uintptr_t followed = followed_.object();
    const Vec3 player = objectPosition(Player::current().object());
    if (followed && objectPosition(followed).distance(player) <= static_cast<float>(targetRules.reach)) {
        add(followed_);
    }
    for (const Crowd::One &one : Crowd::find(gaze, widest)) {
        const Person person = Entity::of(one.object).asPerson();
        if (person && person != followed_) {
            add(person);
        }
    }
}

/* First whom the player follows, then the best of those that nobody looked for yet, then who waits the longest. */
Target *TargetList::nextToCheck() {
    Target *next = nullptr;
    for (Target &target : targets_) {
        if (target.unchecked < checkSeconds) {
            continue;
        }
        if (target.person == followed_) {
            return &target;
        }
        const bool isNew = target.unchecked >= Target::never;
        const bool isNextNew = next && next->unchecked >= Target::never;
        if (!next || (isNew && !isNextNew) || (isNew && target.rank() < next->rank()) ||
            (!isNew && !isNextNew && target.unchecked > next->unchecked)) {
            next = &target;
        }
    }
    return next;
}

Target *TargetList::findNow(const Gaze &gaze, float widest) {
    constexpr int32_t mostChecks = 6;
    clear();
    search(gaze, widest);
    for (int32_t i = 0; i < mostChecks; i++) {
        if (Target *target = nextToCheck()) {
            check(*target, gaze, Shot::NearTheTarget);
        }
        if (Target *target = best(widest)) {
            return target;
        }
    }
    return nullptr;
}

Target *TargetList::followed() {
    for (Target &target : targets_) {
        if (target.person == followed_) {
            return &target;
        }
    }
    return nullptr;
}

Target *TargetList::best(float widest) {
    constexpr float followedPart = 0.6F;
    Target *best = nullptr;
    float bestRank = 0.0F;
    for (Target &target : targets_) {
        if (!target.isVisible() || target.angle > widest + target.halfWidth()) {
            continue;
        }
        const float rank = target.rank() * (target.person == followed_ ? followedPart : 1.0F);
        if (!best || rank < bestRank) {
            best = &target;
            bestRank = rank;
        }
    }
    return best;
}

Target *TargetList::nextTo(const Turn &from, const Turn &direction, const Gaze &gaze) {
    constexpr float leastWay = 0.5F * degree;
    constexpr float steepest = 1.5F; /* how far to the side of the direction, for each step along it */
    const Turn start = gaze.onScreen(from);
    Target *next = nullptr;
    float shortest = 0.0F;
    for (Target &target : targets_) {
        const Turn end = gaze.onScreen(target.turn);
        const Turn way = {.left = withinHalfTurn(end.left - start.left), .up = end.up - start.up};
        const float along = (way.left * direction.left) + (way.up * direction.up);
        const float aside = __builtin_fabsf((way.left * direction.up) - (way.up * direction.left));
        const float length = along + aside;
        if (target.person != followed_ && target.isVisible() && along > leastWay && aside < along * steepest &&
            (!next || length < shortest)) {
            next = &target;
            shortest = length;
        }
    }
    return next;
}
