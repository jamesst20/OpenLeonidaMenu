#include "world/blood.hpp"

#include "common/fixed_list.hpp"
#include "particles/particles.hpp"

using namespace ol;

int32_t blood::amount;

namespace {

/* --- More of it ------------------------------------------------------------------------------- */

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
    static_assert(count(scales) == blood::none, "one scale for each amount");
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

constexpr float reach = 50.0F; /* metres */

void addBlood() {
    constexpr uint32_t framesBetween = 4;
    if (blood::amount == 0 || blood::amount == blood::none) {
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

/* --- None ------------------------------------------------------------------------------------- */

/* The game has its own values for how much there is. Some countries get less of it. */
struct GameBlood {
    struct Wounds {
        float scale = 1.0F;
        uint8_t isLess[2] = {};
        uint8_t padding[2] = {};
    };

    Wounds wounds;
    float sprayScale = 1.0F;

    static GameBlood read() {
        return {
            .wounds = memory::read<Wounds>(menu::addresses::bloodScale.get()),
            .sprayScale = memory::read<float>(menu::addresses::bloodSprayScale.get()),
        };
    }

    void write() const {
        const uintptr_t place = menu::addresses::bloodScale.get();
        memory::write<float>(place, wounds.scale);
        for (uint32_t i = 0; i < sizeof wounds.isLess; i++) {
            memory::write<uint8_t>(place + offsetof(Wounds, isLess) + i, wounds.isLess[i]);
        }
        memory::write<float>(menu::addresses::bloodSprayScale.get(), sprayScale);
    }
};

/* Less than the game ever uses, so it is known for ours when the menu starts again. */
constexpr float almostNothing = 0.01F;
constexpr GameBlood noBlood = {.wounds = {.scale = almostNothing, .isLess = {1, 1}}, .sprayScale = almostNothing};

GameBlood usualBlood;

/* The game sets its values again when its settings change. */
void keepNoBlood() {
    const GameBlood now = GameBlood::read();
    const bool isOurs = now.wounds.scale == noBlood.wounds.scale;
    const bool isWanted = blood::amount == blood::none;
    if (isWanted && !isOurs) {
        usualBlood = now;
        noBlood.write();
    } else if (!isWanted && isOurs) {
        usualBlood.write();
    }
}

void clean(const Person &person) {
    constexpr int32_t allMarks = 17;
    constexpr float aroundThem = 3.0F; /* metres; marks of other things farther away stay */
    menu::natives::pedCleanBlood.call(person);
    menu::natives::pedCleanMarks.call(person, allMarks, 0);
    menu::natives::groundCleanMarks.call(person.position(), aroundThem);
}

void cleanTheHurt(const Entity &entity) {
    const Person person = entity.asPerson();
    if (person.health() < person.maxHealth()) {
        clean(person);
    }
}

void removeBlood() {
    constexpr uint32_t framesBetween = 15;
    if (!areKnown(needs<noBloodNeeds>)) {
        return;
    }
    keepNoBlood();
    if (blood::amount == blood::none && frameNumber() % framesBetween == 0) {
        eachNear(EntityKind::Person, reach, cleanTheHurt);
        clean(Player::current()); /* who may lose nothing in god mode, but still bleeds */
    }
}

/* --- The feature ------------------------------------------------------------------------------ */

void frame() {
    addBlood();
    removeBlood();
}

constexpr Setting settings[] = {
    {"extra_blood", blood::amount, blood::names, 0},
};

} // namespace

const Feature bloodFeature = {
    .settings = settings,
    .init = [] { usualBlood = {}; },
    .frame = frame,
};
