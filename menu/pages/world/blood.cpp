#include "world/blood.hpp"

#include "common/fixed_list.hpp"
#include "particles/particles.hpp"

using namespace ol;

int32_t blood::amount;

namespace {

struct Seen {
    Entity person;
    int32_t health = 0;
    bool isNear = false;
};

FixedList<Seen, 48> people;

Seen *find(const Entity &person) {
    for (Seen &seen : people) {
        if (seen.person == person) {
            return &seen;
        }
    }
    return nullptr;
}

void spray(const Entity &person) {
    constexpr uint32_t chest = 0; /* the middle */
    constexpr float scales[] = {0.0F, 1.0F, 2.0F, 4.0F};
    static_assert(count(blood::names) == count(scales) + 1, "one name for each scale");
    burstParticle(bloodMist, person, chest, scales[blood::amount]);
}

void watch(const Entity &person) {
    const int32_t health = person.health();
    Seen *const seen = find(person);
    if (!seen) {
        people.add({.person = person, .health = health, .isNear = true});
        return;
    }
    if (health < seen->health) {
        spray(person);
    }
    seen->health = health;
    seen->isNear = true;
}

void frame() {
    constexpr uint32_t framesBetween = 4;
    constexpr float reach = 50.0F; /* metres */
    if (blood::amount == 0) {
        people.clear();
        return;
    }
    if (frameNumber() % framesBetween != 0 || !loadParticles(bloodMist.file)) {
        return;
    }
    for (Seen &seen : people) {
        seen.isNear = false;
    }
    eachNear(EntityKind::Person, reach, watch);
    for (int32_t i = people.size() - 1; i >= 0; i--) {
        if (!people[i].isNear) {
            people.remove(i);
        }
    }
}

constexpr Setting settings[] = {
    {"extra_blood", blood::amount, blood::names, 0},
};

} // namespace

const Feature bloodFeature = {.settings = settings, .frame = frame};
