#include "check.hpp"
#include "core/outfit_abi.hpp"
#include "fake_gun.hpp"
#include "fake_street.hpp"

#include "common/fight.hpp"
#include "common/people.hpp"
#include "self/outfits.hpp"

#include <map>

/* Whom the bodyguards attack, and what they wear and carry. */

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
    static uintptr_t emptyGroupTable = 0;
    test::put(menu::addresses::personGroups, &emptyGroupTable);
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

TEST(theRowShowsWhichModelNewGuardsGet) {
    test::start();
    test::openMenu();
    CHECK(test::choose("Bodyguard Menu"));
    CHECK(test::shows(">Random<"));
    CHECK(test::choose("Pick model"));
    test::press(buttons::cross);
    const char *const name = peopleGroups[0].entries[0].name;
    CHECK(test::choose(name));
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::frame();
    CHECK(test::shows(">Pick model<"));
    CHECK(test::shows((">" + std::string(name) + "<").c_str()));
    CHECK(test::choose("Random model per guard"));
    test::frame();
    CHECK(test::shows(">Random<"));
    CHECK(test::choose("Pick model")); /* disabled, so nothing opens */
    test::frame();
    CHECK(test::shows(">Bodyguard Menu<"));
    CHECK(test::choose("Random model per guard"));
    CHECK(test::choose("Pick model"));
    test::frame();
    CHECK(!test::shows(">Random model per guard<"));
}

TEST(thePickedModelIsStillThereNextTime) {
    test::start();
    test::openMenu();
    CHECK(test::choose("Bodyguard Menu"));
    CHECK(test::choose("Pick model"));
    test::press(buttons::cross);
    const char *const name = peopleGroups[0].entries[1].name;
    CHECK(test::choose(name));
    test::press(test::openCombo); /* closed, so that it is saved */
    test::frame();
    const std::string saved = test::game.saved;
    CHECK(saved.find("guard_model=") != std::string::npos);

    const auto rowShows = [](const char *settings, const std::string &value) {
        test::start(settings);
        test::openMenu();
        CHECK(test::choose("Bodyguard Menu"));
        test::frame();
        return test::shows((">" + value + "<").c_str());
    };
    CHECK(rowShows(saved.c_str(), name));
    CHECK(rowShows("guard_model=000000010000000200000003\n", "Random")); /* nobody in the lists */
}

TEST(guardsAttackEnemiesOnce) {
    const Person enemy = meet(PersonGroup::HatesPlayer);
    CHECK_EQUAL(attacks(), 1);
    CHECK_EQUAL(Street::Attack::args[0].u, Street::person(0).handle().lo);
    CHECK_EQUAL(Street::Attack::args[2].u, enemy.handle().lo);
    leave();
}

TEST(aGuardWhoComesDuringTheFightAttacksToo) {
    const Person enemy = meet(PersonGroup::HatesPlayer);
    CHECK_EQUAL(attacks(), 1);
    CHECK(test::choose("Spawn bodyguard(s)"));
    test::frames(10);
    CHECK_EQUAL(attacks(), 1); /* the first one goes on */
    CHECK(Street::Attack::args[0].u != Street::person(0).handle().lo);
    CHECK_EQUAL(Street::Attack::args[2].u, enemy.handle().lo);
    leave();
}

TEST(guardsLeaveTheCrewForAFight) {
    using Leave = test::Recorded<natives::pedLeaveCrew>;
    using Join = test::Recorded<natives::pedJoinCrew>;
    const Person enemy = meet(PersonGroup::HatesPlayer);
    test::Recorded<natives::playerCrew>::use();
    test::Recorded<natives::playerCrew>::result = 1;
    Leave::use();
    Join::use();
    CHECK_EQUAL(attacks(), 1);
    CHECK_EQUAL(Leave::args[0].u, Street::person(0).handle().lo);
    CHECK_EQUAL(Join::count, 0);

    groups[enemy.handle().lo] = PersonGroup::None;
    test::frames(60);
    CHECK_EQUAL(Join::count, 1);
    CHECK_EQUAL(Join::args[0].u, Street::person(0).handle().lo);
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

/* --- Clothes and guns ------------------------------------------------------------------------ */

namespace {

using Load = test::Recorded<natives::outfitLoaded>;
using Wear = test::Recorded<natives::pedWear>;

constexpr uint32_t sight = 10;
constexpr auto rail = WeaponSlot{0x9ebf46a4};

void currentWeapon(NativeContext *context) {
    *static_cast<Weapon *>(context->args[2].p) = Weapon::KloseK17;
}

/* Everybody has two everyday outfits. */
detail::GameOutfit findOutfit(uint64_t /*model*/, uint32_t variant) {
    const bool isThere = variant == outfitNames[1].variant || variant == outfitNames[2].variant;
    return {.id = isThere ? variant : 1, .variant = variant};
}

/* The page about two guards. */
void openLooks() {
    meet(PersonGroup::None);
    test::put(addresses::inventoryOf, +[](uint32_t) -> uintptr_t { return 0; });
    test::putRest(needs<outfitNeeds, Inventory::weaponNeeds, Gun::partNeeds>);
    CHECK(test::choose("Spawn bodyguard(s)"));
    test::frames(10);
    test::put(addresses::outfitFind, findOutfit);
    Load::use();
    Load::result = 1;
    Wear::use();
    CHECK(test::choose("Clothes and guns"));
}

void closeLooks() {
    test::press(buttons::circle);
    leave();
}

} // namespace

TEST(oneGuardGetsOtherClothes) {
    openLooks();
    CHECK(test::choose("Other clothes"));
    test::frames(20);
    CHECK_EQUAL(Wear::count, 2);

    CHECK(test::select("Guard (0 = all)"));
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    Wear::use();
    CHECK(test::choose("Outfit"));
    test::frames(20);
    CHECK_EQUAL(Wear::count, 1);
    CHECK_EQUAL(Wear::args[0].u, Street::person(2).handle().lo);
    CHECK_EQUAL(static_cast<uint32_t>(Wear::args[3].u), outfitNames[1].variant);

    CHECK(test::select("Guard (0 = all)"));
    test::press(buttons::padRight);
    CHECK(test::choose("Other clothes"));
    CHECK_EQUAL(test::game.message, "There is no bodyguard with this number.");
    CHECK(test::select("Guard (0 = all)"));
    for (int32_t i = 0; i < 3; i++) {
        test::press(buttons::padLeft);
    }
    closeLooks();
}

TEST(aNewGuardCanWearARandomOutfit) {
    openLooks();
    test::press(buttons::circle);
    Wear::use();
    CHECK(test::choose("Spawn bodyguard(s)"));
    test::frames(30);
    CHECK_EQUAL(Wear::count, 0);
    CHECK(test::choose("Random outfit per guard"));
    CHECK(test::choose("Spawn bodyguard(s)"));
    test::frames(30);
    CHECK_EQUAL(Wear::count, 1);
    const auto variant = static_cast<uint32_t>(Wear::args[3].u);
    CHECK(variant == outfitNames[1].variant || variant == outfitNames[2].variant);
    CHECK(test::choose("Random outfit per guard"));
    CHECK(test::choose("Clothes and guns"));
    closeLooks();
}

TEST(theGunsOfAllGuardsChangeTogether) {
    openLooks();
    test::FakeGun gun(Weapon::KloseK17);
    gun.sell(sight, rail, test::FakeGun::attachment, {test::FakeGun::optional, test::FakeGun::optic});
    test::put(natives::pedCurrentWeapon, currentWeapon);
    CHECK(test::choose("Weapon Editor"));
    CHECK(test::shows("Klose K17"));
    CHECK(test::choose("Fully equip"));
    test::frames(12);
    CHECK(gun.worn() == std::vector<uint32_t>({sight}));
    CHECK_EQUAL(gun.commits, 2); /* once for each guard */
    test::press(buttons::circle);

    CHECK(test::select("Guard (0 = all)"));
    test::press(buttons::padRight);
    CHECK(test::choose("Weapon Editor"));
    CHECK(test::choose("Attachments"));
    CHECK(test::select("Optic"));
    test::press(buttons::padLeft);
    test::frames(12);
    CHECK(gun.worn().empty());
    CHECK_EQUAL(gun.commits, 3);
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(test::select("Guard (0 = all)"));
    test::press(buttons::padLeft);
    closeLooks();
}
