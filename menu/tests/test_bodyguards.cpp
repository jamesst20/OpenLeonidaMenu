#include "check.hpp"
#include "fake_street.hpp"

#include "common/fight.hpp"

#include <map>

/* Whom the bodyguards attack. */

using namespace ol;

namespace {

using Street = FakeStreet;

std::map<uint64_t, PersonGroup> groups;

void answerGroup(NativeContext *context) {
    context->result[0].u = static_cast<uint32_t>(groups[context->args[0].u]);
}

/* A street with one bodyguard, and somebody of this group. */
Person meet(PersonGroup group) {
    test::start();
    Street::use();
    groups.clear();
    test::put(menu::natives::pedGroup, answerGroup);
    test::putRest(needs<personNeeds, fightNeeds, friendNeeds, Person::followNeeds, natives::pedAccuracy>);
    test::openMenu();
    CHECK(test::choose("Bodyguard Menu"));
    CHECK(test::choose("Spawn bodyguard(s)"));
    test::frames(10);
    groups[Street::person(0).handle().lo] = PersonGroup::Player;
    const Person other = Street::addPerson();
    groups[other.handle().lo] = group;
    Street::Entities::listAs(EntityKind::Person);
    return other;
}

/* How often they were told to attack somebody within a moment. */
int32_t attacks() {
    Street::Attack::use();
    test::frames(120);
    return Street::Attack::count;
}

void nextChoice() {
    CHECK(test::select("They attack"));
    test::press(buttons::padRight);
}

void leave() {
    CHECK(test::choose("Delete all bodyguards"));
}

} // namespace

TEST(guardsAttackEnemiesOnce) {
    const Person enemy = meet(PersonGroup::HatesPlayer);
    CHECK_EQUAL(attacks(), 1);
    CHECK_EQUAL(Street::Attack::args[0].u, Street::person(0).handle().lo);
    CHECK_EQUAL(Street::Attack::args[2].u, enemy.handle().lo);
    leave();
}

TEST(guardsAttackThePoliceOnlyWhenTold) {
    meet(PersonGroup::Police);
    CHECK_EQUAL(attacks(), 0);
    nextChoice();
    CHECK_EQUAL(attacks(), 1);
    leave();
}

TEST(guardsAttackEverybodyButFriends) {
    const Person stranger = meet(PersonGroup::None);
    nextChoice();
    CHECK_EQUAL(attacks(), 0);
    nextChoice();
    CHECK_EQUAL(attacks(), 1);
    groups[stranger.handle().lo] = PersonGroup::Player;
    CHECK_EQUAL(attacks(), 0);

    nextChoice();
    groups[stranger.handle().lo] = PersonGroup::HatesPlayer;
    CHECK_EQUAL(attacks(), 0);
    leave();
}
