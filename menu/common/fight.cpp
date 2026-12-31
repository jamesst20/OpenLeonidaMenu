#include "common/fight.hpp"

using namespace ol;

namespace {

/* What the game keeps about a group, or 0. */
uintptr_t findGroup(PersonGroup name) {
    constexpr uint32_t mostGroups = 300;
    struct Pair {
        PersonGroup name;
        uintptr_t group;
    };
    const uintptr_t groups = menu::addresses::personGroups.get();
    const uintptr_t pairs = memory::readPointer(groups);
    const uint32_t count = pairs ? memory::read<uint16_t>(groups + 8) : 0;
    for (uint32_t i = 0; i < count && i < mostGroups; i++) {
        const auto pair = memory::read<Pair>(pairs + (i * sizeof(Pair)));
        if (pair.name == name) {
            return memory::isReadable(pair.group, 1) ? pair.group : 0;
        }
    }
    return 0;
}

void setCombatFlags(const Person &person, List<const uint8_t> flags, bool on) {
    for (const uint8_t flag : flags) {
        menu::natives::pedCombatFlag.call(person, flag, on);
    }
}

} // namespace

PersonGroup groupOf(const Person &person) {
    return menu::natives::pedGroup.call<PersonGroup>(person);
}

void setGroup(const Person &person, PersonGroup group) {
    natives::pedSetGroup.call(person, group, 0);
}

bool isEnemy(const Person &person) {
    const PersonGroup group = groupOf(person);
    return (group == PersonGroup::Zombies || group == PersonGroup::HatesPlayer) && person.isAlive();
}

bool isFriend(const Person &person) {
    constexpr uint32_t mostOpinions = 300;
    constexpr uint8_t respect = 1;
    constexpr uint8_t like = 2;
    const PersonGroup name = groupOf(person);
    if (name == PersonGroup::Player) {
        return true;
    }
    const uintptr_t group = findGroup(name);
    const uintptr_t player = findGroup(PersonGroup::Player);
    if (!group || !player) {
        return false;
    }
    const auto index = memory::read<uint16_t>(player + menu::values::groupIndex.get());
    if (index >= mostOpinions) {
        return false;
    }
    const auto opinion = memory::read<uint8_t>(group + menu::values::groupOpinions.get() + index);
    return opinion == respect || opinion == like;
}

void makeBrave(const Person &person) {
    constexpr uint8_t braveFlags[] = {6, 7, 16, 17, 23, 36, 43, 102};
    constexpr uint8_t carefulFlags[] = {138, 143, 154};
    constexpr int32_t best = 2;
    constexpr int32_t moveForward = 2;
    setCombatFlags(person, braveFlags, true);
    setCombatFlags(person, carefulFlags, false);
    menu::natives::pedCombatAbility.call(person, best);
    menu::natives::pedCombatMovement.call(person, moveForward);
    menu::natives::pedIgnoreEvents.call(person, true);
}

void calmDown(const Entity &entity) {
    const Person person = entity.asPerson();
    if (groupOf(person) == PersonGroup::HatesPlayer) {
        setGroup(person, PersonGroup::None);
    }
    menu::natives::pedIgnoreEvents.call(person, false);
    person.stop();
}

bool fightsPlayer(const Person &person) {
    return menu::natives::pedInCombat.call<bool>(person, Player::current());
}

bool isAgainstPlayer(const Person &person) {
    return isEnemy(person) || fightsPlayer(person);
}

void killEntity(const Entity &entity) {
    if (entity.health() <= 0) {
        return;
    }
    if (const Vehicle vehicle = entity.asVehicle()) {
        vehicle.explode();
    } else if (const Person person = entity.asPerson()) {
        person.kill();
    }
}
