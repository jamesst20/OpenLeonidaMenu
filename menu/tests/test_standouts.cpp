#include "check.hpp"
#include "fake_texts.hpp"

#include "common/game_lists.hpp"
#include "core/search.hpp"
#include "ol/ol.hpp"
#include "vehicle/vehicle.hpp"

#include <algorithm>
#include <string>
#include <string_view>

/* Standout vehicles: the looks that the game has a name for. */

using namespace ol;

namespace {

/* The game calls the text like the look, with "_name" behind. */
void name(test::FakeTexts &texts, int32_t slot, const char *look, const char *text) {
    const uint32_t key = textKeyOf((std::string(look) + "_name").c_str());
    texts.added.push_back({.kind = &texts.plainKind, .textOrCount = text, .forms = nullptr});
    texts.groups[test::FakeTexts::groupOf(key)].put(slot, key, texts.added.back());
}

/* Three vans and a sports car. */
void nameSome(test::FakeTexts &texts) {
    name(texts, 0, "yougaxl_unique_millport_strippedcar_preset1", "DriveShaft Youga");
    name(texts, 1, "yougaxl_amb_fortflaccid_preset1", "Acid Youga");
    name(texts, 2, "youga2_amb_lovefist_preset1", "Love Fist Youga");
    name(texts, 3, "banshee_unique_hamlet_liftedracecar_preset1", "DriveShaft Banshee");
}

const Item *rowCalled(const Page &page, const char *label) {
    const auto *const row = std::ranges::find_if(page.items, [&](const Item &item) {
        return item.kind() == ItemKind::Action && std::string_view(item.label()) == label;
    });
    return row == page.items.end() ? nullptr : row;
}

int32_t rowsCalled(const Page &page, const char *label) {
    int32_t rows = 0;
    for (const Item &item : page.items) {
        rows += item.kind() == ItemKind::Action && std::string_view(item.label()) == label ? 1 : 0;
    }
    return rows;
}

} // namespace

TEST(listsTheLooksThatTheGameHasANameFor) {
    test::start();
    test::FakeTexts texts;
    nameSome(texts);

    standoutsPage.opened(standoutsPage);
    CHECK_EQUAL(standoutsPage.items.size(), 2); /* only the kinds that have some */
    const Page *vans = nullptr;
    for (const Item &group : standoutsPage.items) {
        if (std::string_view(group.label()) == nameOf(VehicleKind::Van)) {
            vans = &group.page();
        }
    }
    CHECK(vans != nullptr);
    if (!vans) {
        return;
    }
    vans->opened(*vans);
    CHECK_EQUAL(vans->items.size(), 3);
    CHECK_EQUAL(rowsCalled(*vans, "DriveShaft Youga"), 1);
    CHECK_EQUAL(rowsCalled(*vans, "Love Fist Youga"), 1);
    CHECK_EQUAL(rowsCalled(*vans, "DriveShaft Banshee"), 0);
}

TEST(aSearchFindsStandoutsByTheirNames) {
    test::start();
    test::FakeTexts texts;
    nameSome(texts);
    const Page &found = search(menuDefinition.firstPage, "driveshaft");
    const Item *const van = rowCalled(found, "DriveShaft Youga");
    const Item *const car = rowCalled(found, "DriveShaft Banshee");
    CHECK(van && car);
    if (!van || !car) {
        return;
    }
    /* Each keeps its own picture, although all kinds of vehicles share the same rows. */
    const uint64_t vanPicture = infoOf(VehicleModel::YougaXL79)->picture.name;
    const uint64_t carPicture = infoOf(VehicleModel::Banshee)->picture.name;
    CHECK(vanPicture != carPicture);
    CHECK_EQUAL(found.picture(*van).name, vanPicture);
    CHECK_EQUAL(found.picture(*car).name, carPicture);
    CHECK_EQUAL(rowsCalled(search(menuDefinition.firstPage, "bravado"), "DriveShaft Youga"), 0);
}

TEST(aStandoutKeepsItsIdInEveryLanguage) {
    test::start();
    test::FakeTexts texts;
    name(texts, 0, "yougaxl_unique_millport_strippedcar_preset1", "Youga de carretera");
    const Page &found = search(menuDefinition.firstPage, "carretera");
    const Item *const van = rowCalled(found, "Youga de carretera");
    CHECK(van && van->fixedId() && std::string_view(van->fixedId()) == "'79 Youga XL - Millport Stripped Car");
}

TEST(saysSoWhileTheGameHasNoNames) {
    test::start();
    const test::FakeTexts texts;
    standoutsPage.opened(standoutsPage);
    CHECK_EQUAL(standoutsPage.items.size(), 1);
    CHECK(standoutsPage.items[0].kind() == ItemKind::Info);
}
