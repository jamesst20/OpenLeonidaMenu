#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "teleport/found.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <map>
#include <set>
#include <string>

using namespace ol;

namespace {

using Place = test::Recorded<natives::entitySetPosition>;

constexpr uint32_t jumpState = 0x9164bfef;
constexpr uint32_t story = 0x5b5eeffe;

std::set<uint32_t> cardsHad;
std::map<uint32_t, uint32_t> jumpStates; /* none there means that the save does not have it */
bool isPercentKnown;
int32_t reads;

const FoundList &listOfFirst(FoundIn place) {
    for (const FoundList &list : foundLists) {
        if (list.place == place) {
            return list;
        }
    }
    return foundLists[0];
}

/* The stunt jumps are the first list of jumps. */
const FoundList &stunts() {
    return listOfFirst(FoundIn::Jumps);
}

const CatalogGroup &groupNamed(List<const CatalogGroup> groups, const char *name) {
    for (const CatalogGroup &group : groups) {
        if (std::strcmp(group.name, name) == 0) {
            return group;
        }
    }
    return groups[0];
}

void start() {
    test::start();
    Place::use();
    cardsHad.clear();
    jumpStates.clear();
    isPercentKnown = true;
    reads = 0;
    test::put(
        menu::natives::collectibleFound, +[](NativeContext *context) {
            reads++;
            context->result[0].i = cardsHad.contains(static_cast<uint32_t>(context->args[0].u)) ? 1 : 0;
        });
    test::put(menu::natives::collectibleKindFound, +[](NativeContext *context) { context->result[0].i = 3; });
    test::put(
        menu::natives::collectibleKindTotal,
        +[](NativeContext *context) { context->result[0].i = context->args[0].u == 0x2f6d591b ? 99 : 125; });
    test::put(
        menu::natives::saveBits, +[](NativeContext *context) {
            reads++;
            const auto *const name = static_cast<const uint32_t *>(context->args[0].p);
            const bool isJump = name[0] == jumpState && jumpStates.contains(name[1]);
            const uint32_t state = isJump ? jumpStates[name[1]] : 0;
            std::memcpy(context->args[1].p, &state, sizeof state);
            context->result[0].u = name[2] == story && (isJump || name[0] != jumpState) ? 1 : 0;
        });
    test::put(
        menu::natives::saveNumber, +[](NativeContext *context) {
            constexpr float percent = 43.5888F;
            std::memcpy(context->args[1].p, &percent, sizeof percent);
            context->result[0].u = isPercentKnown ? 1 : 0;
        });
    test::putRest(needs<Player::teleportNeeds>);
    for (const FoundList &list : foundLists) {
        for (const uint32_t id : list.ids) {
            if (list.place == FoundIn::Jumps) {
                jumpStates[id] = 0;
            }
        }
    }
}

/* Long enough to look at everything once. */
void lookAtAll() {
    test::frames(60);
}

void openPage(const char *first, const char *second) {
    test::openMenu();
    CHECK(rows::choose(first));
    CHECK(rows::choose(second));
}

} // namespace

TEST(everythingToFindHasAnIdOfItsOwn) {
    std::set<uint32_t> ids[3];
    int32_t size = 0;
    for (const FoundList &list : foundLists) {
        CHECK_EQUAL(list.places.size(), list.ids.size());
        for (const uint32_t id : list.ids) {
            CHECK(ids[static_cast<int32_t>(list.place)].insert(id).second);
        }
        size += list.places.size();
    }
    CHECK_EQUAL(size, 480 + 195 + 41);
}

TEST(theGameIsOnlyAskedWhileARowShowsIt) {
    start();
    test::frames(100);
    CHECK_EQUAL(reads, 0);
    openPage("Teleport", "Collectibles");
    reads = 0;
    test::frame();
    CHECK(reads > 0);
    CHECK(reads <= 16);
    test::press(test::openCombo);
    test::frames(100);
    reads = 0;
    test::frames(100);
    CHECK_EQUAL(reads, 0);
}

TEST(groupsSayHowManyThePlayerHas) {
    start();
    const FoundList &cards = foundLists[0];
    cardsHad = {cards.ids[0], cards.ids[2]};
    openPage("Teleport", "Collectibles");
    lookAtAll();
    CHECK(test::shows(">2/480<"));
    CHECK(test::shows(">3/125<"));
    CHECK(test::shows(">3/99<"));
    CHECK(rows::choose("Cards"));
    lookAtAll();
    CHECK(test::shows((">2/" + std::to_string(cards.places.size()) + "<").c_str()));
}

TEST(whatThePlayerHasGetsACheckMark) {
    start();
    const FoundList &jumps = stunts();
    jumpStates[jumps.ids[1]] = 3; /* with its challenge */
    jumpStates[jumps.ids[2]] = 2; /* not done */
    openPage("Teleport", "Jumps & sights");
    CHECK(rows::choose("Stunt jumps"));
    lookAtAll();
    CHECK(found::stateOf(jumps.places[0]) == found::State::Missing);
    CHECK(found::stateOf(jumps.places[1]) == found::State::Found);
    CHECK(found::stateOf(jumps.places[2]) == found::State::Missing);
    CHECK(rows::select(jumps.places[1].name));
    CHECK(selectedItem() != nullptr);
    CHECK_EQUAL(selectedItem()->currentIcon().texture, icons::check);
    CHECK(rows::select(jumps.places[0].name));
    CHECK_EQUAL(selectedItem()->currentIcon().texture, 0U);
}

TEST(theNearestMissingOneIsWhereThePlayerGoes) {
    start();
    const CatalogGroup &group = groupNamed(sightGroups, "Stunt jumps");
    const List<const CatalogGroup> groups = {&group, 1};
    const CatalogEntry *const first = found::nearestMissing(groups, fake::playerPosition);
    CHECK(first != nullptr);
    openPage("Teleport", "Jumps & sights");
    CHECK(rows::choose("Stunt jumps"));
    lookAtAll();
    CHECK(test::shows(first->name));

    /* Done since it was seen last, so the next one it is. */
    jumpStates[stunts().ids[static_cast<int32_t>(first - group.entries.begin())]] = 1;
    CHECK(rows::choose("Nearest one missing"));
    test::frames(200);
    const CatalogEntry *const second = found::nearestMissing(groups, fake::playerPosition);
    CHECK(second != nullptr);
    CHECK(second != first);
    CHECK((Place::argument<Vec3>(2) - positionOf(*second)).horizontal().length() < 0.2F);
}

TEST(nothingIsMissingWhenThePlayerHasAll) {
    start();
    for (auto &[id, state] : jumpStates) {
        state = 1;
    }
    openPage("Teleport", "Jumps & sights");
    CHECK(rows::choose("Knife flights"));
    lookAtAll();
    CHECK(test::shows("You have all"));
    CHECK(rows::choose("Nearest one missing"));
    test::frames(200);
    CHECK_EQUAL(Place::count, 0);
    CHECK(test::game.message.find("You have all of these") != std::string::npos);
}

TEST(nothingIsSaidAboutWhatTheGameDoesNotTell) {
    start();
    jumpStates.clear();
    openPage("Teleport", "Jumps & sights");
    lookAtAll();
    CHECK(!test::shows("/130<"));
    CHECK(!found::isCountedFor(groupNamed(sightGroups, "Statues")));
    CHECK(!found::isCountedFor(groupNamed(collectibleGroups, "Meteorites")));
    CHECK(!found::isCountedFor(groupNamed(collectibleGroups, "Safes")));
    CHECK(!found::isKnownFor(groupNamed(collectibleGroups, "Doubloons")));
    CHECK(rows::choose("Knife flights"));
    CHECK(rows::choose("Nearest one missing"));
    test::frames(200);
    CHECK_EQUAL(Place::count, 0);
    CHECK(test::game.message.find("does not tell") != std::string::npos);
}

TEST(theProgressPageHasTheWholeGame) {
    start();
    openPage("Story & progress", "Progress");
    lookAtAll();
    CHECK(test::shows(">43.6%<"));
    CHECK(test::shows(">0/480<"));
    CHECK(test::shows(">3/99<"));
    CHECK(test::shows("Stunt jumps"));
    CHECK(test::shows(">0/130<"));
    CHECK(!test::shows("Statues"));
    isPercentKnown = false;
    lookAtAll();
    CHECK(!test::shows(">43.6%<"));
}
