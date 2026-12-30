#include "animations/people.hpp"

#include "common/fixed_list.hpp"
#include "common/tasks.hpp"
#include "who/who.hpp"

using namespace ol;

namespace animated {

namespace {

who::People chosen;
FixedList<Person, 2> pair;

/* Everybody who got an animation and was not stopped yet. */
class Players {
  public:
    /* Whoever plays one already stops first. */
    void add(const Person &person, const Doing &doing) {
        stop(person);
        if (people_.isFull()) {
            forgetGone();
        }
        if (people_.isFull()) {
            people_.remove(0);
        }
        people_.add({
            .person = person,
            .doing = doing,
            .askedAt = frameNumber(),
            .isEndingLast = isDoing(person, TaskKind::ThingToDo),
        });
    }

    void stop(const Person &person) {
        const int32_t place = placeOf(person);
        if (place >= 0) {
            person.stop();
            people_.remove(place);
        }
    }

    void stopAll() {
        for (const Playing &each : people_) {
            if (each.person) {
                each.person.stop();
            }
        }
        forget();
    }

    void forget() { people_.clear(); }

    /* Call it in every frame. */
    void update() {
        for (Playing &each : people_) {
            if (each.doing.thing) {
                each.update();
            }
        }
    }

    int32_t activeCount() {
        forgetGone();
        return people_.size();
    }

    [[nodiscard]] Active activeAt(int32_t index) const {
        if (index < 0 || index >= people_.size()) {
            return {};
        }
        return {.person = people_[index].person, .doing = people_[index].doing};
    }

    [[nodiscard]] Doing doingOf(const Person &person) const {
        const int32_t index = placeOf(person);
        return index < 0 || people_[index].isOver ? Doing{} : people_[index].doing;
    }

  private:
    struct Playing {
        Person person;
        Doing doing;
        uint32_t askedAt = 0;
        bool isEndingLast = false; /* they still get up from what they did before */
        bool hasBegun = false;
        bool isOver = false;

        void update() {
            constexpr uint32_t longestStart = 600; /* frames; it takes them some seconds to begin */
            const bool isBusy = isDoing(person, TaskKind::ThingToDo);
            isEndingLast = isEndingLast && isBusy;
            hasBegun = hasBegun || (isBusy && !isEndingLast);
            isOver = !isBusy && (hasBegun || frameNumber() - askedAt > longestStart);
        }
    };

    /* -1 for somebody who has none. */
    [[nodiscard]] int32_t placeOf(const Person &person) const {
        for (int32_t i = 0; i < people_.size(); i++) {
            if (people_[i].person == person) {
                return i;
            }
        }
        return -1;
    }

    void forgetGone() {
        for (int32_t i = people_.size() - 1; i >= 0; i--) {
            const Person &person = people_[i].person;
            if (!person || !person.isAlive() || people_[i].isOver) {
                people_.remove(i);
            }
        }
    }

    FixedList<Playing, mostActive> people_;
};

static_assert(mostActive >= 2 * LockedChoice::most, "room for everyone in who");

Players players;

Person nearestPerson() {
    constexpr float reach = 15.0F; /* metres */
    static Person nearest;
    static float best;
    nearest = {};
    best = reach;
    eachNear(EntityKind::Person, reach, [](const Entity &entity) {
        const Person person = entity.asPerson();
        const float distance = person.distanceTo(Player::current());
        if (mayPlay(person) && distance <= best) {
            nearest = person;
            best = distance;
        }
    });
    return nearest;
}

} // namespace

bool mayPlay(const Person &person) {
    return person.isOut() && !person.vehicle() && !person.isAnimal() && person.isAlive();
}

void choosePeople() {
    chosen = who::others();
    if (who::isPlayer()) {
        chosen.add(Player::current());
    }
}

void chooseThese(List<const Person> people) {
    chosen.clear();
    for (const Person &person : people) {
        if (!chosen.add(person)) {
            break;
        }
    }
}

void addPlaying(const Person &person, const Doing &doing) {
    players.add(person, doing);
}

void stopThese(List<const Person> people) {
    for (const Person &person : people) {
        players.stop(person);
    }
}

void stopOne(const Person &person) {
    players.stop(person);
}

int32_t activeCount() {
    return players.activeCount();
}

Active activeAt(int32_t index) {
    return players.activeAt(index);
}

Person nearestPersonOnFoot() {
    return nearestPerson();
}

List<const Person> readyPeople(const Doing &next) {
    for (int32_t i = chosen.size() - 1; i >= 0; i--) {
        if (!mayPlay(chosen[i])) {
            chosen.remove(i);
        }
    }
    for (const Person &person : chosen) {
        players.add(person, next);
    }
    return {chosen.begin(), chosen.size()};
}

List<const Person> readyPairWith(const Person &preferred) {
    constexpr float reach = 15.0F; /* metres */
    const Person player = Player::current();
    const bool usePreferred =
        preferred && preferred != player && mayPlay(preferred) && preferred.distanceTo(player) <= reach;
    const Person partner = usePreferred ? preferred : nearestPerson();
    pair.clear();
    if (!partner || !mayPlay(player)) {
        return {};
    }
    const Person both[] = {player, partner};
    for (const Person &person : both) {
        pair.add(person);
        players.add(person, {});
    }
    return {pair.begin(), pair.size()};
}

List<const Person> readyPair() {
    return readyPairWith({});
}

Doing doingOf(const Person &person) {
    return players.doingOf(person);
}

void explainNobody() {
    showProblem(who::isNobody ? "Nobody is chosen." : "There is nobody on foot to do it.");
}

void stopPeople() {
    if (who::isPlayer()) {
        players.stop(Player::current());
    }
    for (const Person &person : who::others()) {
        players.stop(person);
    }
}

void stopPair() {
    for (const Person &person : pair) {
        players.stop(person);
    }
    pair.clear();
}

void update() {
    players.update();
}

void stopEverybody() {
    players.stopAll();
}

void forgetEverybody() {
    players.forget();
    pair.clear();
    chosen.clear();
}

} // namespace animated
