#include "check.hpp"
#include "fake_texts.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

using namespace ol;
using test::FakeTexts;

namespace {

constexpr uint32_t crowbar = static_cast<uint32_t>(Weapon::Crowbar);

} // namespace

TEST(findsTheGamesTexts) {
    test::startWithoutHud();
    FakeTexts texts;
    const VehicleInfo &buffalo = *infoOf(VehicleModel::Buffalo07);
    texts.groups[FakeTexts::groupOf(crowbar)].put(3, crowbar, texts.withForms);
    texts.groups[FakeTexts::groupOf(buffalo.textKey)].put(5, buffalo.textKey, texts.plain);

    CHECK_EQUAL(gameText(crowbar), "Pied-de-biche");
    CHECK_EQUAL(nameOf(*infoOf(Weapon::Crowbar)), "Pied-de-biche");
    CHECK_EQUAL(nameOf(buffalo), "Buffalo (2007)");
}

TEST(looksInTheNextGroupAfterAFullOne) {
    test::startWithoutHud();
    FakeTexts texts;
    const int32_t first = FakeTexts::groupOf(crowbar);
    for (int32_t i = 0; i < 16; i++) {
        texts.groups[first].put(i, crowbar + 0x100U + static_cast<uint32_t>(i), texts.plain);
    }
    texts.groups[1 - first].put(0, crowbar, texts.withForms);
    CHECK_EQUAL(gameText(crowbar), "Pied-de-biche");
}

TEST(readsManyTextsFromOneFile) {
    test::startWithoutHud();
    CHECK(!TextFile::with(crowbar));

    FakeTexts texts;
    const uint32_t first = texts.add("One");
    const uint32_t second = texts.add("Two");
    const TextFile file = TextFile::with(first);
    CHECK(static_cast<bool>(file));
    CHECK_EQUAL(file.text(second), "Two");
    CHECK(file.text(crowbar) == nullptr);
    CHECK(!TextFile::with(crowbar));
    CHECK(TextFile().text(first) == nullptr);
}

TEST(usesEnglishNamesWithoutTheGames) {
    test::startWithoutHud();
    CHECK(gameText(crowbar) == nullptr);

    const FakeTexts texts;
    CHECK(gameText(0) == nullptr);
    CHECK(gameText(crowbar) == nullptr);
    CHECK_EQUAL(nameOf(*infoOf(Weapon::Crowbar)), "Crowbar");
}

TEST(findsTheNameOfAVehiclePart) {
    struct Field {
        uint32_t kind;
        const uint32_t *values;
        uint16_t count;
    };
    struct Item {
        uint32_t id;
        uint8_t unknown1[0xc];
        const Field *fields;
        uint16_t fieldCount;
        uint8_t unknown2[0x16];
    };
    struct Catalog {
        uint8_t unknown[0x110];
        const Item *items;
        uint16_t count;
    };

    constexpr uint32_t dragChute = 0xb5660094;

    test::startWithoutHud();
    FakeTexts texts;
    texts.groups[FakeTexts::groupOf(crowbar)].put(3, crowbar, texts.withForms);
    const uint32_t englishKey = dragChute;
    const uint32_t key = crowbar;
    const Field fields[] = {{.kind = 1, .values = nullptr, .count = 0},
                            {.kind = 0x73186832, .values = &key, .count = 1}};
    const Field englishFields[] = {{.kind = 0x73186832, .values = &englishKey, .count = 1}};
    const Item items[] = {
        {.id = 5, .unknown1 = {}, .fields = fields, .fieldCount = 1, .unknown2 = {}},
        {.id = 8, .unknown1 = {}, .fields = fields, .fieldCount = 2, .unknown2 = {}},
        {.id = 9, .unknown1 = {}, .fields = englishFields, .fieldCount = 1, .unknown2 = {}},
    };
    const Catalog catalog = {.unknown = {}, .items = items, .count = 3};
    const Catalog *pointer = &catalog;
    test::put(addresses::itemCatalog, &pointer);

    CHECK_EQUAL(nameOf(VehiclePart{.id = 1, .slot = PartSlot::Engine, .item = 8}), "Pied-de-biche");
    CHECK_EQUAL(nameOf(VehiclePart{.id = 1, .slot = PartSlot::DragChute, .item = 9}), "Drag Chute");
    CHECK(nameOf(VehiclePart{.id = 1, .slot = PartSlot::Engine, .item = 5}) == nullptr);
    CHECK(nameOf(VehiclePart{.id = 1, .slot = PartSlot::Engine, .item = 6}) == nullptr);
    CHECK(nameOf(VehiclePart{}) == nullptr);
}
