#include "check.hpp"
#include "fake_street.hpp"

#include "common/topple.hpp"
#include "recorded.hpp"

#include <cstring>

/* Possess and clone in the Self Menu. */

using namespace ol;

namespace {

using Street = FakeStreet;
using Become = test::Recorded<menu::natives::playerBecome>;
using Attack = Street::Attack;
using Stop = Street::StopTasks;
using Walk = test::Recorded<natives::pedWalkTo>;
using Harm = test::Recorded<natives::entitySetHealth>;

constexpr size_t archetypeField = 0x20;
constexpr uint32_t human = 0xf6a70676;
constexpr uint32_t deer = 1;

/* The start of a model's data, where FakeStreet has the species. */
struct Archetype {
    uint32_t species;
    uint32_t unknown[31];
};

Archetype archetypes[4]; /* of the player, and of those on the street */

void setSpecies(int32_t slot, uint32_t kind) {
    archetypes[slot + 1].species = kind;
    Street::Entities::set(slot, archetypeField, static_cast<const Archetype *>(&archetypes[slot + 1]));
}

void setPlayerSpecies(uint32_t kind) {
    const Archetype *const own = archetypes;
    archetypes[0].species = kind;
    std::memcpy(fake::playerObject + archetypeField, &own, sizeof own);
}

template <typename Fill> void openPage(Fill fill) {
    test::start();
    Street::use();
    Street::Entities::listAs(EntityKind::Person);
    Become::use();
    Become::result = 1;
    Walk::use();
    Harm::use();
    test::putRest(needs<nearbyNeeds, natives::entityKeep, Person::healthNeeds, Topple::needs, natives::pedWalkTo>);
    fill();
    test::openMenu();
    CHECK(test::choose("Self Menu"));
    CHECK(test::choose("Possess and clone"));
}

void pull(int32_t frames) {
    for (int32_t i = 0; i < frames; i++) {
        test::frame(buttons::r2);
    }
}

void letGo() {
    test::frames(2);
}

} // namespace

TEST(becomesTheNearestAnimal) {
    openPage([] {
        Street::addPerson(fake::playerPosition + Vec3{.x = 3.0F});
        Street::addPerson(fake::playerPosition + Vec3{.x = 30.0F});
        setSpecies(0, human);
        setSpecies(1, deer);
    });
    CHECK(test::choose("Become the nearest animal"));
    CHECK_EQUAL(Become::count, 1);
    CHECK_EQUAL(Become::args[1].u, Street::person(1).handle().lo);
    CHECK(test::choose("Return to my character"));
    CHECK_EQUAL(Become::count, 2);

    setSpecies(1, human);
    CHECK(test::choose("Become the nearest animal"));
    CHECK_EQUAL(Become::count, 2);
}

TEST(attacksWhoIsInFrontOfAnAnimal) {
    openPage([] {
        Street::addPerson(fake::playerPosition - (Player::current().forward() * 2.0F));
        Street::addPerson(fake::playerPosition + (Player::current().forward() * 5.0F));
        setSpecies(0, human);
        setSpecies(1, human);
    });
    setPlayerSpecies(human);
    CHECK(test::choose("Attack with R2 as an animal"));
    pull(5);
    CHECK_EQUAL(Attack::count, 0);
    letGo();

    setPlayerSpecies(deer);
    pull(40);
    CHECK_EQUAL(Walk::count, 2);
    CHECK_EQUAL(Walk::args[0].u, Player::current().handle().lo);
    CHECK_EQUAL(Attack::count, 0);

    Street::place(1, fake::playerPosition + Vec3{.x = 1.0F});
    pull(30);
    CHECK_EQUAL(Attack::count, 1);
    CHECK_EQUAL(Attack::args[2].u, Street::person(1).handle().lo);
    CHECK_EQUAL(Harm::count, 0);
    pull(30);
    CHECK_EQUAL(Harm::count, 1);
    CHECK_EQUAL(Harm::args[0].u, Street::person(1).handle().lo);
    CHECK_EQUAL(Harm::args[2].u, 60);
    CHECK_EQUAL(Stop::count, 0);
    letGo();
    CHECK_EQUAL(Stop::count, 1);

    CHECK(test::choose("Attack with R2 as an animal"));
    pull(30);
    CHECK_EQUAL(Walk::count, 2);
    letGo();
}
