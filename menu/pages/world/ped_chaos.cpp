#include "world/ped_chaos.hpp"

#include "common/arming.hpp"
#include "common/fight.hpp"
#include "common/fixed_list.hpp"

using namespace ol;

namespace pedChaos {

namespace {

constexpr float radius = 60.0F; /* metres */

/* --- Fights ---------------------------------------------------------------------------------- */

enum class Chaos : uint8_t { Off, Riot, Aggressive, Purge };

/* Groups that nobody belongs to. */
constexpr auto oneSide = static_cast<PersonGroup>(0xe3410bc9);
constexpr auto otherSide = static_cast<PersonGroup>(0x80f4c78b);

struct Fighter {
    Person person;
    PersonGroup group; /* the one they had */

    friend constexpr bool operator==(const Fighter &a, const Fighter &b) { return a.person == b.person; }
};

/* The people who fight, and what they were before. */
class Fight {
  public:
    void change(Chaos kind) {
        if (kind != kind_) {
            calmDown();
            kind_ = kind;
        }
    }

    void update() {
        constexpr uint32_t framesBetween = 30;
        if (kind_ == Chaos::Off || frameNumber() % framesBetween != 0) {
            return;
        }
        forgetGone();
        const int32_t before = fighters_.size();
        for (const Person &person : findPeople()) {
            constexpr int32_t mostAtOnce = 6;
            if (fighters_.size() - before < mostAtOnce) {
                add(person);
            }
        }
    }

    void forgetAll() {
        fighters_.clear();
        kind_ = Chaos::Off;
    }

  private:
    static constexpr int32_t most = 48;
    using People = FixedList<Person, most * 2>;

    static const People &findPeople() {
        static People people;
        people.clear();
        eachNear(EntityKind::Person, radius, [](const Entity &entity) { people.add(entity.asPerson()); });
        return people;
    }

    void add(const Person &person) {
        const PersonGroup group = groupOf(person);
        if (fighters_.isFull() || !person.isStreetLife() || person.isAnimal() || group == PersonGroup::Player ||
            fighters_.has({.person = person, .group = group})) {
            return;
        }
        const Person target = nextTarget();
        setGroup(person, nextGroup());
        makeBrave(person);
        if (target) {
            person.attack(target);
        }
        fighters_.add({.person = person, .group = group});
    }

    /* In a purge, every second one is against the player. */
    [[nodiscard]] bool isPurger() const { return kind_ == Chaos::Purge && fighters_.size() % 2 == 0; }

    [[nodiscard]] PersonGroup nextGroup() const {
        if (kind_ == Chaos::Aggressive) {
            return PersonGroup::HatesPlayer;
        }
        return isPurger() ? otherSide : oneSide;
    }

    [[nodiscard]] Person nextTarget() const {
        if (kind_ == Chaos::Aggressive || isPurger()) {
            return Player::current();
        }
        return fighters_.isEmpty() ? Person() : fighters_[fighters_.size() - 1].person;
    }

    void forgetGone() {
        for (int32_t i = fighters_.size() - 1; i >= 0; i--) {
            if (!fighters_[i].person) {
                fighters_.remove(i);
            }
        }
    }

    void calmDown() {
        forgetGone();
        for (const Fighter &fighter : fighters_) {
            setGroup(fighter.person, fighter.group);
            menu::natives::pedIgnoreEvents.call(fighter.person, false);
            fighter.person.stop();
        }
        fighters_.clear();
    }

    FixedList<Fighter, most> fighters_;
    Chaos kind_ = Chaos::Off;
};

Fight fight;

/* --- Guns ------------------------------------------------------------------------------------ */

constexpr Weapon gun = Weapon::KloseK17;

FixedList<Person, 24> armed;
Arming arming;

void arm(const Entity &entity) {
    const Person person = entity.asPerson();
    if (!armed.isFull() && person.isStreetLife() && person.isOut() && !person.isAnimal() && arming.give(person, gun)) {
        armed.add(person);
    }
}

void frame() {
    if (arming.isDone()) {
        for (const Person &person : armed) {
            person.inventory().equip(gun);
        }
        armed.clear();
    }
    fight.change(static_cast<Chaos>(choice));
    fight.update();
}

void reset() {
    fight.forgetAll();
    armed.clear();
    arming.forget();
}

} // namespace

int32_t choice;
const char *const names[] = {"Off", "Riot", "Aggressive", "Purge", nullptr};

void armNearby() {
    armed.clear();
    eachNear(EntityKind::Person, radius, arm);
    if (armed.isEmpty()) {
        showProblem("Nobody nearby can take a gun.");
    }
}

} // namespace pedChaos

const Feature pedChaosFeature = {.init = pedChaos::reset, .frame = pedChaos::frame};
