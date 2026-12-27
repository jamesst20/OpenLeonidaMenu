#include "check.hpp"
#include "common/parts_abi.hpp"
#include "core/outfit_abi.hpp"
#include "fake_natives.hpp"
#include "fake_shapes.hpp"
#include "fake_wardrobe.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <vector>

using namespace ol;

/* --- The parts of the game ------------------------------------------------------------------- */

namespace {

constexpr uint32_t builds = 0x1e047664;
constexpr uint32_t muscles = 0x0fb7213c;
constexpr uint32_t fats = 0x2f4a4518;
constexpr uint32_t shirts = 1;

/* Muscles count from 0x100, and fat from 0x200. The second build is for somebody else. */
constexpr uint32_t firstMuscle = 0x100;
constexpr uint32_t firstFat = 0x200;
constexpr uint32_t slimBuild = 0x300;
constexpr uint32_t otherBuild = 0x301;
constexpr uint32_t wideBuild = 0x302;
constexpr uint32_t shirt = 0x500;

struct Property {
    uint32_t name;
    uint32_t unknown[2];
    uint32_t count;
    const uint32_t *value;
};

struct Part {
    uint32_t id;
    uint32_t parent;
    uint32_t unknown1[4];
    uint32_t group;
    uint32_t unknown2[5];
    const Property *properties;
    uint16_t propertyCount;
    uint8_t unknown3[0x1e];
};

static_assert(offsetof(Part, properties) == 0x30, "parts must match the game");
static_assert(sizeof(Part) == 0x58, "parts must match the game");

/* A bucket of the game's hash table. The order in it says nothing. */
struct Bucket {
    static constexpr int32_t size = 16;
    static constexpr uint8_t empty = 0xff;

    struct Slot {
        uint32_t id;
        uint32_t place;
        uint32_t unknown;
    };

    uint8_t state[size];
    Slot slots[size];
};

struct PartTable {
    uint64_t unknown1[2];
    const Part *parts;
    uint32_t bucketCount;
    uint32_t unknown2;
    const Bucket *buckets;
};

Part parts[32];
int32_t partCount;
Bucket buckets[2];
const PartTable table = {.unknown1 = {}, .parts = parts, .bucketCount = 2, .unknown2 = 0, .buckets = buckets};

void addPart(uint32_t id, uint32_t group, const Property *property = nullptr) {
    Bucket &bucket = buckets[id % 2];
    int32_t slot = Bucket::size - 1;
    while (bucket.state[slot] != Bucket::empty) {
        slot--;
    }
    bucket.state[slot] = 1;
    bucket.slots[slot] = {.id = id, .place = static_cast<uint32_t>(partCount), .unknown = 0};

    Part &part = parts[partCount++];
    part = {};
    part.id = id;
    part.group = group;
    part.properties = property;
    part.propertyCount = property ? 1 : 0;
}

uintptr_t findPart(uintptr_t in, uint32_t id) {
    CHECK(in == reinterpret_cast<uintptr_t>(&table));
    const Part *const end = parts + partCount;
    const Part *const part =
        std::find_if(static_cast<const Part *>(parts), end, [id](const Part &each) { return each.id == id; });
    return part == end ? 0 : reinterpret_cast<uintptr_t>(part);
}

void makeParts() {
    constexpr uint32_t fits = 0xfa177698;
    static constexpr uint32_t jason = 1;
    static constexpr uint32_t lucia = 2;
    static constexpr Property forJason = {.name = fits, .unknown = {}, .count = 1, .value = &jason};
    static constexpr Property forLucia = {.name = fits, .unknown = {}, .count = 1, .value = &lucia};
    constexpr uint32_t muscleCount = 4;
    constexpr uint32_t fatCount = 21;
    partCount = 0;
    std::memset(buckets, Bucket::empty, sizeof buckets);
    for (uint32_t i = 0; i < muscleCount; i++) {
        addPart(firstMuscle + i, muscles);
    }
    for (uint32_t i = 0; i < fatCount; i++) {
        addPart(firstFat + i, fats);
    }
    addPart(slimBuild, builds, &forJason);
    addPart(otherBuild, builds, &forLucia);
    addPart(wideBuild, builds, &forJason);
    addPart(shirt, shirts);
}

/* --- Lists of parts --- */

/* The game has room for two. */
struct PartListData {
    static constexpr int32_t most = 100;

    struct Entry {
        uint32_t part;
        uint32_t unknown;
    };

    uint64_t outfit;
    uint32_t variant;
    uint8_t unknown1[0x40];
    uint32_t count;
    Entry *entries;
    uint8_t unknown2[0x28];
};

static_assert(offsetof(PartListData, count) == 0x4c, "lists must match the game");
static_assert(sizeof(PartListData) == 0x80, "lists must match the game");

constexpr uint64_t loadedOutfit = 0x1122334455667788; /* which FakeWardrobe takes for a loaded one too */
constexpr uint32_t loadedVariant = 5;

PartListData lists[2];
PartListData::Entry entries[2][PartListData::most];
int32_t openLists;
bool canLoad;
std::vector<uint32_t> worn;

bool wears(uint32_t part) {
    return std::ranges::find(worn, part) != worn.end();
}

PartListData &listOf(const NativeSlot &number) {
    return lists[number.u & 1U];
}

void add(PartListData &list, uint32_t part) {
    list.entries[list.count++].part = part;
}

void openList(NativeContext *context) {
    const uint32_t number = lists[0].entries ? 1 : 0;
    lists[number] = {};
    lists[number].entries = entries[number];
    openLists++;
    context->result[0].u = 0x10000U | number;
}

void closeList(NativeContext *context) {
    listOf(context->args[0]).entries = nullptr;
    openLists--;
}

void copyWorn(NativeContext *context) {
    CHECK_EQUAL(context->args[0].u, fake::player.lo);
    for (const uint32_t part : worn) {
        add(listOf(context->args[2]), part);
    }
    context->result[0].u = 1;
}

void addToList(NativeContext *context) {
    add(listOf(context->args[0]), static_cast<uint32_t>(context->args[1].u));
}

void removeFromList(NativeContext *context) {
    PartListData &list = listOf(context->args[0]);
    for (uint32_t i = 0; i < list.count; i++) {
        if (list.entries[i].part == static_cast<uint32_t>(context->args[1].u)) {
            list.entries[i] = list.entries[--list.count];
        }
    }
}

bool loadList(uint32_t number, int32_t flags, menu::abi::PartListLoadOptions) {
    CHECK_EQUAL(flags, 6);
    PartListData &list = lists[number & 1U];
    list.outfit = loadedOutfit;
    list.variant = loadedVariant;
    worn.clear();
    for (uint32_t i = 0; i < list.count; i++) {
        worn.push_back(list.entries[i].part);
    }
    return true;
}

/* --- The player ------------------------------------------------------------------------------ */

constexpr uint32_t luciaOwner = 0x072b3ff4;

constexpr size_t sizeField = 0x5c;

constexpr uint32_t biceps = 0xc0fd5915;
constexpr uint32_t fatBelly = 0xefc858c0;
constexpr uint32_t thinBelly = 0x74a5940e;

FakeShapes shapes;

float bodySize() {
    float size = 0.0F;
    std::memcpy(&size, fake::playerObject + sizeField, sizeof size);
    return size;
}

void makePerson(uint64_t model = FakeShapes::lucia) {
    shapes.make(model, {{biceps, 0.25F}, {fatBelly, 0.1F}, {thinBelly, 0.0F}});
}

/* --- The page -------------------------------------------------------------------------------- */

using Wear = test::Recorded<natives::pedWear>;
using SaveParts = test::Recorded<menu::natives::characterSaveParts>;

void openBody() {
    test::start();
    makeParts();
    makePerson();
    std::memset(lists, 0, sizeof lists);
    openLists = 0;
    canLoad = true;
    worn = {shirt, wideBuild};
    Wear::use();
    SaveParts::use();
    test::put(natives::outfitLoaded, +[](NativeContext *context) { context->result[0].u = canLoad ? 1 : 0; });
    test::put(addresses::outfitFind, +[](uint64_t, uint32_t) { return detail::GameOutfit{}; });
    test::put(addresses::outfitLoad, +[](const detail::GameOutfit *, int32_t, void *, detail::OutfitLoadOptions) {});
    test::put(addresses::outfitRelease, +[](const detail::GameOutfit *) {});
    test::put(menu::natives::partListOpen, openList);
    test::put(menu::natives::partListClose, closeList);
    test::put(menu::natives::partListCopyWorn, copyWorn);
    test::put(menu::natives::partListCopyBody, copyWorn);
    test::put(menu::natives::partListAdd, addToList);
    test::put(menu::natives::partListRemove, removeFromList);
    test::put(menu::natives::playerNumber, +[](NativeContext *context) { context->result[0].u = 3; });
    test::put(
        menu::natives::playerCharacter,
        +[](NativeContext *context) { context->result[0].u = context->args[0].u == 3 ? luciaOwner : 0; });
    test::put(menu::addresses::parts, &table);
    test::put(menu::addresses::partFind, findPart);
    test::put(menu::addresses::partLists, lists);
    test::put(menu::addresses::partListLoad, loadList);
    test::openMenu();
    CHECK(test::choose("Self Menu"));
    CHECK(test::choose("Player Model Menu"));
    CHECK(test::choose("Body shape"));
}

/* Presses so many times, and waits until the body has changed. */
void change(const char *row, uint32_t button, int32_t times = 1) {
    CHECK(test::select(row));
    for (int32_t i = 0; i < times; i++) {
        test::press(button);
    }
    test::frames(3);
}

} // namespace

TEST(wearsAndSavesAPartOfTheBody) {
    constexpr uint32_t bodyList = 0x3db5f65a;
    openBody();
    change("Muscle", buttons::padRight);
    CHECK_EQUAL(Wear::args[2].u, loadedOutfit);
    CHECK_EQUAL(Wear::args[3].u, loadedVariant);
    CHECK_EQUAL(worn.size(), 3);
    CHECK(wears(shirt) && wears(wideBuild) && wears(firstMuscle));
    CHECK_EQUAL(SaveParts::count, 0);
    test::frames(45);
    CHECK_EQUAL(SaveParts::count, 1);
    CHECK_EQUAL(SaveParts::args[0].u, luciaOwner);
    CHECK_EQUAL(SaveParts::args[2].u, bodyList);
    CHECK_EQUAL(openLists, 0);

    change("Muscle", buttons::padRight);
    CHECK(wears(firstMuscle + 1) && !wears(firstMuscle));
    change("Muscle", buttons::padLeft, 2);
    CHECK(wears(firstMuscle + 3) && !wears(firstMuscle + 1)); /* the last one changes nothing */
}

TEST(theMiddleOfABodySliderIsNormal) {
    openBody();
    change("Body fat", buttons::padRight);
    CHECK(wears(firstFat));
    change("Body fat", buttons::padLeft, 2);
    CHECK(wears(firstFat + 10) && !wears(firstFat));
    change("Body fat", buttons::padRight);
    CHECK(wears(firstFat + 20));
}

TEST(offersOnlyTheBuildsThatFit) {
    openBody();
    change("Build", buttons::padLeft);
    CHECK(wears(slimBuild) && !wears(otherBuild) && !wears(wideBuild));
}

TEST(saysWhenABodyDoesNotLoad) {
    openBody();
    canLoad = false;
    change("Muscle", buttons::padRight);
    test::frames(310);
    CHECK_EQUAL(Wear::count, 0);
    CHECK_EQUAL(openLists, 0);
    CHECK_EQUAL(test::game.help, "The body did not load. Try again.");
}

TEST(slidersAddToTheNormalBody) {
    openBody();
    change("Biceps", buttons::padRight, 4);
    CHECK_EQUAL(shapes[biceps], 0.45F);
    shapes[biceps] = 0.5F; /* the game made the body again */
    test::frames(3);
    CHECK_EQUAL(shapes[biceps], 0.7F);
    CHECK(test::choose("Reset body"));
    test::frames(3);
    CHECK_EQUAL(shapes[biceps], 0.5F);
}

TEST(fineSlidersGoBothWays) {
    openBody();
    change("Controls", buttons::padRight);
    change("Belly fat (%)", buttons::padLeft, 2);
    CHECK_EQUAL(shapes[thinBelly], 0.1F);
    CHECK_EQUAL(shapes[fatBelly], 0.1F);
    change("Body fat (%)", buttons::padRight, 6);
    CHECK_EQUAL(shapes[thinBelly], 0.0F);
    CHECK_EQUAL(shapes[fatBelly], 0.3F);
    CHECK(test::choose("Reset body"));
    change("Controls", buttons::padLeft);
}

TEST(makesTheWholeBodyLarger) {
    openBody();
    change("Body size (%)", buttons::padRight, 2);
    CHECK_EQUAL(bodySize(), 0.1F);
    CHECK(test::choose("Reset body"));
    test::frames(3);
    CHECK_EQUAL(bodySize(), 0.0F);
}

TEST(leavesAnotherModelAlone) {
    openBody();
    test::press(buttons::circle);
    makePerson(0x1234);
    CHECK(test::choose("Body shape"));
    change("Muscle", buttons::padRight);
    change("Biceps", buttons::padRight);
    CHECK_EQUAL(Wear::count, 0);
    CHECK_EQUAL(shapes[biceps], 0.25F);
}

TEST(findsAPartBehindManyOthers) {
    openBody();
    test::press(buttons::circle);
    worn.assign(80, shirt);
    worn.push_back(slimBuild);
    worn.push_back(firstMuscle + 1);
    CHECK(test::choose("Body shape"));
    change("Muscle", buttons::padRight);
    CHECK(wears(firstMuscle + 2) && !wears(firstMuscle + 1)); /* it was at 2 */
}

TEST(savesABodyAndUsesItAgain) {
    openBody();
    CHECK(test::select("In this slot"));
    test::frame();
    CHECK(test::shows("Empty"));
    CHECK(test::choose("Use saved body"));
    CHECK_EQUAL(test::game.help, "This slot is empty.");

    change("Muscle", buttons::padRight);
    change("Biceps", buttons::padRight, 4);
    change("Body size (%)", buttons::padRight, 2);
    CHECK(test::choose("Save current body here"));
    test::frame();
    CHECK(test::shows("For women"));
    CHECK(test::choose("Reset body"));
    test::frames(3);
    CHECK(!wears(firstMuscle));
    CHECK_EQUAL(shapes[biceps], 0.25F);

    CHECK(test::choose("Use saved body"));
    test::frames(3);
    CHECK(wears(firstMuscle) && wears(wideBuild) && wears(shirt));
    CHECK_EQUAL(shapes[biceps], 0.45F);
    CHECK_EQUAL(bodySize(), 0.1F);

    CHECK(test::choose("Clear this slot"));
    test::frame();
    CHECK(test::shows("Empty"));
    CHECK(test::choose("Reset body"));
    test::frames(3);
}

TEST(anOutfitBringsItsBodyBack) {
    using test::FakeWardrobe;
    constexpr uint32_t gown = 70;
    constexpr uint32_t skirt = 71;
    openBody();
    FakeWardrobe wardrobe;
    wardrobe.sell(gown, ClothesSlot::Dresses, FakeWardrobe::women);
    wardrobe.sell(skirt, ClothesSlot::Skirts, FakeWardrobe::women);
    wardrobe.wear({gown});
    change("Muscle", buttons::padRight);
    CHECK(wears(firstMuscle));
    test::press(buttons::circle);
    CHECK(test::choose("Wardrobe Menu"));
    CHECK(test::choose("Save my body shape with it"));
    CHECK(test::choose("Save current outfit here"));
    CHECK_EQUAL(test::game.help, "Outfit saved, with your body shape.");
    test::frame();
    CHECK(test::shows("1 pieces and body"));

    test::press(buttons::circle);
    CHECK(test::choose("Body shape"));
    CHECK(test::choose("Reset body"));
    test::frames(3);
    CHECK(!wears(firstMuscle));
    wardrobe.wear({skirt});
    test::press(buttons::circle);
    CHECK(test::choose("Wardrobe Menu"));
    CHECK(test::choose("Wear saved outfit"));
    test::frames(5);
    CHECK(wears(firstMuscle));
    CHECK(wardrobe.worn() == std::vector<uint32_t>{skirt}); /* the clothes wait for the body */
    test::frames(60);
    CHECK(wardrobe.worn() == std::vector<uint32_t>{gown});

    CHECK(test::choose("Save my body shape with it"));
    CHECK(test::choose("Save current outfit here"));
    CHECK_EQUAL(test::game.help, "Outfit saved.");
    test::frame();
    CHECK(!test::shows("and body"));
    CHECK(test::choose("Clear this slot"));
}

TEST(keepsNegativeSlidersInASavedBody) {
    openBody();
    change("Controls", buttons::padRight);
    change("Belly fat (%)", buttons::padLeft, 2);
    CHECK(test::choose("Save current body here"));
    CHECK(test::choose("Reset body"));
    test::frames(3);
    CHECK_EQUAL(shapes[thinBelly], 0.0F);
    CHECK(test::choose("Use saved body"));
    test::frames(3);
    CHECK_EQUAL(shapes[thinBelly], 0.1F);
    CHECK(test::choose("Clear this slot"));
    CHECK(test::choose("Reset body"));
    change("Controls", buttons::padLeft);
}

TEST(aSavedBodyIsForOneCharacter) {
    openBody();
    CHECK(test::choose("Save current body here"));
    test::press(buttons::circle);
    makePerson(FakeShapes::jason);
    CHECK(test::choose("Body shape"));
    CHECK(test::choose("Use saved body"));
    test::frames(3);
    CHECK_EQUAL(test::game.help, "This body does not fit this character.");
    CHECK_EQUAL(Wear::count, 0);
    CHECK(test::choose("Clear this slot"));
}
