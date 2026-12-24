#include "world/world.hpp"

#include "common/fight.hpp"

using namespace ol;

namespace {

constexpr float radius = 100.0F; /* metres */

bool allies;
bool everyone;

void protect(const Entity &person, bool on) {
    natives::entityInvincible.call(person, on);
    natives::pedKeepSeat.call(person, on);
}

bool isChosen(const Entity &person) {
    return everyone || (allies && person.isFromMission() && isFriend(person.asPerson()));
}

void protectChosen(const Entity &person) {
    if (isChosen(person)) {
        protect(person, true);
    }
}

void releaseOthers(const Entity &person) {
    if (!isChosen(person)) {
        protect(person, false);
    }
}

void changed() {
    eachNear(EntityKind::Person, radius * 2.0F, releaseOthers);
}

void frame() {
    constexpr uint32_t framesBetween = 20;
    if ((allies || everyone) && frameNumber() % framesBetween == 0) {
        eachNear(EntityKind::Person, radius, protectChosen);
    }
}

constexpr auto protectNeeds = listOf<nearbyNeeds, natives::entityInvincible, natives::pedKeepSeat>;

constexpr Item items[] = {
    Toggle("Partner & mission allies", allies).onChange(changed).needs(needs<protectNeeds, friendNeeds>),
    Toggle("All nearby peds", everyone).onChange(changed).needs(needs<protectNeeds>),
};

} // namespace

const Feature pedGodFeature = {.frame = frame};

const Page pedGodPage = {.title = "Ped god mode", .items = items};
