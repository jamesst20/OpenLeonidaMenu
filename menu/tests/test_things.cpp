#include "check.hpp"
#include "fake_wardrobe.hpp"
#include "game.hpp"
#include "recorded.hpp"
#include "items/item_pickups.hpp"
#include "items/items.hpp"
#include "teleport/finds.hpp"
#include "teleport/place_list.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <set>
#include <string>

using namespace ol;

/* What the player has found, carries and wears. */

namespace {

struct Node {
    uint32_t record;
    uint32_t unknown;
    const uint8_t *state;
    const Node *next;
};

constexpr uint32_t bucketCount = 7;

struct Finds {
    alignas(8) uint8_t manager[0x60];
    const Node *buckets[bucketCount];
    Node nodes[4];
    alignas(8) uint8_t states[4][0x28];
    const void *managerAt;
} data;

const CatalogEntry *entryOf(int32_t find) {
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            for (const CatalogEntry &entry : group.entries) {
                if (entry.id == allFinds[find].entry) {
                    return &entry;
                }
            }
        }
    }
    return nullptr;
}

/* The first four things of the list. The first and the third are found. */
void fillFinds() {
    data = {};
    for (int32_t i = 0; i < 4; i++) {
        const uint32_t record = allFinds[i].record;
        data.states[i][0x20] = i % 2 == 0 ? 5 : 0;
        data.nodes[i] = {.record = record, .unknown = 0, .state = data.states[i], .next = data.buckets[record % bucketCount]};
        data.buckets[record % bucketCount] = &data.nodes[i];
    }
    const void *buckets = data.buckets;
    std::memcpy(data.manager + 0x48, &buckets, sizeof buckets);
    std::memcpy(data.manager + 0x50, &bucketCount, sizeof bucketCount);
    data.managerAt = data.manager;
    test::put(menu::addresses::discoverables, &data.managerAt);
}

} // namespace

TEST(readsWhatWasFound) {
    test::start("");
    CHECK_EQUAL(countFinds().all, 0); /* a game without the address */
    CHECK(!isFound(*entryOf(0)));
    fillFinds();
    CHECK_EQUAL(countFinds().all, 4);
    CHECK_EQUAL(countFinds().found, 2);
    CHECK(isFound(*entryOf(0)));
    CHECK(!isFound(*entryOf(1)));
    CHECK(isFound(*entryOf(2)));
    CHECK(!isFound(*entryOf(9))); /* not in the table */
    data.managerAt = nullptr;     /* no save is loaded */
    CHECK_EQUAL(countFinds().all, 0);
    CHECK(!isFound(*entryOf(0)));
}

TEST(aBrokenTableIsLeftAlone) {
    test::start("");
    fillFinds();
    const uint32_t tooMany = 0x20000;
    std::memcpy(data.manager + 0x50, &tooMany, sizeof tooMany);
    CHECK_EQUAL(countFinds().all, 0);
    fillFinds();
    for (Node &node : data.nodes) {
        node.next = &node; /* a ring */
    }
    CHECK(countFinds().all <= static_cast<int32_t>(64 * bucketCount));
}

TEST(theListOfFindsIsSorted) {
    CHECK(allFinds.size() > 700);
    for (int32_t i = 1; i < allFinds.size(); i++) {
        CHECK(allFinds[i - 1].entry < allFinds[i].entry);
    }
}

TEST(marksWhatWasFound) {
    test::start("");
    test::putRest(needs<Player::teleportNeeds>);
    fillFinds();
    test::openMenu();
    CHECK(test::choose("Teleport"));
    CHECK(test::choose("Mark what I have found"));
    test::frames(2);
    CHECK(test::game.help.find("The game counts 2 of 4 finds.") != std::string::npos);
}

TEST(staysOnTheFeet) {
    using SetFlag = test::Recorded<natives::pedSetFlag>;
    using CanFall = test::Recorded<menu::natives::pedCanRagdoll>;
    test::start("player_upright=1\n");
    SetFlag::use();
    CanFall::use();
    test::frames(3);
    CHECK(SetFlag::count > 0);
    CHECK_EQUAL(SetFlag::args[2].i, 0x419);
    CHECK_EQUAL(SetFlag::args[3].u, 1);
    CHECK_EQUAL(CanFall::args[2].u, 0);
    test::openMenu();
    CHECK(test::choose("Player"));
    CHECK(test::choose("No ragdoll"));
    test::frames(3);
    CHECK_EQUAL(SetFlag::args[3].u, 0);
    CHECK_EQUAL(CanFall::args[2].u, 1);
}

TEST(everyItemIsListedOnce) {
    std::set<uint64_t> ids;
    for (const CatalogGroup &group : itemGroups) {
        CHECK(group.entries.size() > 0);
        CHECK(group.entries.size() <= Catalog::mostEntries);
        for (const CatalogEntry &entry : group.entries) {
            CHECK(ids.insert(entry.id).second);
        }
    }
}

TEST(putsAHatOnAndTakesItOff) {
    constexpr uint32_t cap = 0x100;
    constexpr uint32_t beanie = 0x200;
    constexpr uint32_t shirt = 0x300;
    constexpr uint32_t trousers = 0x400;
    test::start("");
    test::FakeWardrobe wardrobe;
    wardrobe.sell(cap, ClothesSlot::Hats, test::FakeWardrobe::men);
    wardrobe.sell(beanie, ClothesSlot::Hats, test::FakeWardrobe::men);
    wardrobe.sell(shirt, ClothesSlot::TShirts, test::FakeWardrobe::men);
    wardrobe.sell(trousers, ClothesSlot::Trousers, test::FakeWardrobe::men);
    wardrobe.name(cap, "Cap", "Red");
    wardrobe.name(beanie, "Beanie", "Blue");
    wardrobe.wear({shirt, trousers});
    test::openMenu();
    CHECK(test::choose("Clothes and looks"));
    CHECK(test::choose("Wardrobe"));
    CHECK(test::choose("Head"));
    CHECK(test::choose("Hats"));
    CHECK(test::choose("Beanie, Blue"));
    test::frames(70);
    CHECK(wardrobe.worn() == std::vector<uint32_t>({beanie, shirt, trousers}));
    CHECK(test::choose("Cap, Red"));
    test::frames(70);
    CHECK(wardrobe.worn() == std::vector<uint32_t>({cap, shirt, trousers}));
    CHECK(test::choose("Cap, Red"));
    test::frames(70);
    CHECK(wardrobe.worn() == std::vector<uint32_t>({shirt, trousers}));
    CHECK_EQUAL(wardrobe.drafts, 0);
}

/* --- Unlocking --------------------------------------------------------------------------------- */

namespace {

int32_t marks;
uint32_t lastAmount;
uint32_t lastShown;
bool isHiddenNow;
bool isStubborn;

void mark(uint8_t *state, uint32_t amount, uint32_t shows) {
    marks++;
    lastAmount = amount;
    lastShown = shows;
    state[0x20] = isStubborn ? state[0x20] : state[0x20] | 5;
}

void markCounted(uint8_t *state, uint32_t amount, uint32_t shows) {
    mark(state, amount, shows);
}

void strange(uint8_t * /*state*/, uint32_t /*amount*/, uint32_t /*shows*/) {
    marks += 1000;
}

bool isHidden(const uint8_t * /*state*/) {
    return isHiddenNow;
}

uintptr_t functionsOf[21];

void fillForUnlock(void (*markFunction)(uint8_t *, uint32_t, uint32_t)) {
    fillFinds();
    marks = 0;
    isHiddenNow = isStubborn = false;
    functionsOf[2] = reinterpret_cast<uintptr_t>(isHidden);
    functionsOf[16] = reinterpret_cast<uintptr_t>(markFunction);
    const uintptr_t *const functions = functionsOf;
    for (auto &state : data.states) {
        std::memcpy(state, &functions, sizeof functions);
    }
    test::put(menu::addresses::findMark, mark);
    test::put(menu::addresses::findMarkCounted, markCounted);
}

} // namespace

TEST(theGameItselfMarksAFind) {
    test::start("");
    CHECK(unlockFind(*entryOf(1), true) == Unlock::Failed); /* a game without the addresses */
    for (auto *function : {mark, markCounted}) {
        fillForUnlock(function);
        CHECK(unlockFind(*entryOf(1), true) == Unlock::Done);
        CHECK_EQUAL(marks, 1);
        CHECK_EQUAL(lastAmount, 1U);
        CHECK_EQUAL(lastShown, 1U);
        CHECK(isFound(*entryOf(1)));
        CHECK(unlockFind(*entryOf(1), true) == Unlock::Already);
        CHECK(unlockFind(*entryOf(0), true) == Unlock::Already);
        CHECK(unlockFind(*entryOf(9), true) == Unlock::Already); /* no record */
        CHECK_EQUAL(marks, 1);
        CHECK(unlockFind(*entryOf(3), false) == Unlock::Done);
        CHECK_EQUAL(lastShown, 0U);
    }
}

TEST(neverCallsAFunctionItDoesNotKnow) {
    test::start("");
    fillForUnlock(strange);
    CHECK(unlockFind(*entryOf(1), true) == Unlock::Failed);
    CHECK_EQUAL(marks, 0);
    fillForUnlock(mark);
    std::memset(data.states[1], 0, 8);
    CHECK(unlockFind(*entryOf(1), true) == Unlock::Failed);
    CHECK_EQUAL(marks, 0);
}

TEST(leavesHiddenFindsAloneAndSeesWhenItFailed) {
    test::start("");
    fillForUnlock(mark);
    isHiddenNow = true;
    CHECK(unlockFind(*entryOf(1), true) == Unlock::Hidden);
    CHECK_EQUAL(marks, 0);
    isHiddenNow = false;
    isStubborn = true;
    CHECK(unlockFind(*entryOf(1), true) == Unlock::Failed);
}

TEST(unlocksOneAndThenEverything) {
    test::start("unlock_shows_each=0");
    fillForUnlock(mark);
    test::openMenu();
    CHECK(test::choose("Teleport"));
    CHECK(test::choose("Unlock what can be found (test)"));
    CHECK(test::choose("Unlock the next one"));
    const int32_t first = marks;
    CHECK(first <= 1);
    CHECK(test::choose("Unlock every list"));
    test::frames(60);
    CHECK_EQUAL(marks, first); /* it only asks at first */
    CHECK(test::choose("Unlock every list"));
    for (int32_t i = 0; i < 300; i++) {
        test::game.clock += 16'667;
        test::frame();
    }
    CHECK_EQUAL(marks, 2);
    CHECK_EQUAL(countFinds().found, 4);
    CHECK(test::game.help.find("Nothing is left here.") != std::string::npos);
}

TEST(stopsAtTheFirstThatFails) {
    test::start("");
    fillForUnlock(mark);
    isStubborn = true;
    test::openMenu();
    CHECK(test::choose("Teleport"));
    CHECK(test::choose("Unlock what can be found (test)"));
    CHECK(test::choose("Unlock every list"));
    CHECK(test::choose("Unlock every list"));
    test::frames(200);
    CHECK_EQUAL(marks, 1);
    CHECK(test::game.help.find("did not accept") != std::string::npos);
}

/* --- Pickups ----------------------------------------------------------------------------------- */

TEST(putsAnItemOnTheGround) {
    using Create = test::Recorded<menu::natives::pickupCreate>;
    using Loaded = test::Recorded<natives::modelLoaded>;
    using Request = test::Recorded<natives::modelRequest>;
    using Release = test::Recorded<natives::modelRelease>;
    const ItemPickup &pickup = itemPickups[0];
    test::start("");
    Create::use();
    Loaded::use();
    Request::use();
    Release::use();
    pickupWay = 0;
    dropItem(pickup.item);
    test::frames(20);
    CHECK_EQUAL(Create::count, 0); /* not before the model is there */
    Loaded::result = 1;
    test::frames(10);
    CHECK_EQUAL(Create::count, 1);
    CHECK_EQUAL(Release::count, 1);
    CHECK_EQUAL(static_cast<uint32_t>(Create::args[0].u), pickup.pickup);
    CHECK_EQUAL(Create::args[4].i, 1);
    CHECK_EQUAL(Create::args[6].u, pickup.model);
    CHECK_EQUAL(static_cast<uint32_t>(Create::args[7].u), 0U);
    CHECK_EQUAL(static_cast<uint32_t>(Create::args[11].u), 0U);
    for (const int32_t way : {1, 2}) {
        pickupWay = way;
        dropItem(pickup.item);
        test::frames(10);
        CHECK_EQUAL(static_cast<uint32_t>(Create::args[way == 1 ? 11 : 7].u), pickup.item);
        CHECK_EQUAL(static_cast<uint32_t>(Create::args[way == 1 ? 7 : 11].u), 0U);
    }
    pickupWay = 0;
    dropItem(12345);
    test::frames(10);
    CHECK_EQUAL(Create::count, 3);
}

TEST(givesUpWhenTheModelNeverLoads) {
    using Create = test::Recorded<menu::natives::pickupCreate>;
    using Loaded = test::Recorded<natives::modelLoaded>;
    test::start("");
    Create::use();
    Loaded::use();
    dropItem(itemPickups[0].item);
    test::frames(400);
    CHECK_EQUAL(Create::count, 0);
    CHECK_EQUAL(test::game.help, "The game could not load it. Try again.");
}
