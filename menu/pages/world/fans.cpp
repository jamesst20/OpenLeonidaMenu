#include "world/fans.hpp"

#include "common/fixed_list.hpp"

using namespace ol;

bool fansOn;

namespace {

constexpr float findRadius = 30.0F; /* metres */
constexpr float loseRadius = 60.0F;

class Fan {
  public:
    Fan() = default;
    explicit Fan(const Person &person) : person_(person) {
        menu::natives::pedIgnoreEvents.call(person, true); /* or they soon walk on */
    }

    [[nodiscard]] bool is(const Person &person) const { return person_ == person; }

    [[nodiscard]] bool isLost() const { return !person_ || !person_.isAlive() || distance() > loseRadius; }

    void update() {
        constexpr float closeEnough = 4.0F; /* metres */
        constexpr float tooFar = 7.0F;
        if (distance() > (isCheering_ ? tooFar : closeEnough)) {
            come();
        } else if (!isCheering_) {
            cheer();
        }
    }

    void letGo() const {
        if (person_) {
            menu::natives::pedIgnoreEvents.call(person_, false);
            person_.stop();
        }
    }

  private:
    [[nodiscard]] float distance() const {
        return objectPosition(person_.object()).distance(Player::current().position());
    }

    /* They stop on their own side of the player, so they stand around them and look at them. */
    void come() {
        constexpr float space = 2.5F; /* metres */
        const Vec3 player = Player::current().position();
        const Vec3 side = (objectPosition(person_.object()) - player).horizontal().normalized();
        if (isCheering_) {
            person_.stop();
            isCheering_ = false;
        }
        person_.walkTo(player + (side * space), Pace::Run);
    }

    void cheer() {
        constexpr int32_t untilStopped = -1;
        constexpr float anyTime = -1.0F;
        constexpr uint32_t ways[] = {
            textKeyOf("stand_cheer"),
            textKeyOf("stand_cheer"),
            textKeyOf("stand_cheer_drink"),
        };
        menu::natives::pedDo.call(person_, ways[randomBelow(count(ways))], untilStopped, 1, 0, anyTime, 0);
        isCheering_ = true;
    }

    Person person_;
    bool isCheering_ = false;
};

FixedList<Fan, 16> fans;

bool isFan(const Person &person) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Fan &fan : fans) {
        if (fan.is(person)) {
            return true;
        }
    }
    return false;
}

void invite(const Entity &entity) {
    const Person person = entity.asPerson();
    if (fans.isFull() || isFan(person) || !person.isStreetLife() || !person.isOut() || !person.isAlive() ||
        person.isAnimal() || person.vehicle()) {
        return;
    }
    const PersonGroup group = groupOf(person);
    if (group != PersonGroup::Police && group != PersonGroup::Player && group != PersonGroup::HatesPlayer) {
        fans.add(Fan(person));
    }
}

void frame() {
    constexpr uint32_t framesBetween = 30;
    if (!fansOn) {
        for (const Fan &fan : fans) {
            fan.letGo();
        }
        fans.clear();
        return;
    }
    if (frameNumber() % framesBetween != 0) {
        return;
    }
    for (int32_t i = fans.size() - 1; i >= 0; i--) {
        if (fans[i].isLost()) {
            fans[i].letGo();
            fans.remove(i);
        }
    }
    eachNear(EntityKind::Person, findRadius, invite);
    for (Fan &fan : fans) {
        fan.update();
    }
}

} // namespace

const Feature fansFeature = {.init = [] { fans.clear(); }, .frame = frame};
