#include "check.hpp"
#include "common/parts_abi.hpp"
#include "core/outfit_abi.hpp"
#include "fake_keyboard.hpp"
#include "fake_natives.hpp"
#include "fake_shapes.hpp"
#include "recorded.hpp"

#include "settings/settings.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <utility>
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

/* The builds that the story has for the body types of its characters, by their real ids. */
constexpr uint32_t luciaBuilds[] = {0x9d40f390, 0x29a6278b, 0x0493f95d, 0x22a15897, 0xd3dd051d,
                                    0x4f23a9d1, 0xe3213548, 0x595dfcfc, 0x7a9cf563};
constexpr uint32_t enhancedLucia = 0x4eec8703;
constexpr uint32_t jasonBuilds[] = {0x3d95302f, 0xd88fe72d, 0xbe8672b5, 0xac77002e, 0xbe097ca3,
                                    0x01b58f25, 0x154286cd, 0x8595c4c1, 0xd6304f1e};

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

Part parts[64];
int32_t partCount;
Bucket buckets[8];
const PartTable table = {.unknown1 = {}, .parts = parts, .bucketCount = 8, .unknown2 = 0, .buckets = buckets};

void addPart(uint32_t id, uint32_t group, const Property *property = nullptr) {
    Bucket &bucket = buckets[id % 8];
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

void makeParts(bool hasStoryBuilds = false) {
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
    for (int32_t i = 0; hasStoryBuilds && i < ol::count(luciaBuilds); i++) {
        addPart(luciaBuilds[i], builds, &forLucia);
        addPart(jasonBuilds[i], builds, &forJason);
    }
    if (hasStoryBuilds) {
        addPart(enhancedLucia, builds, &forLucia);
    }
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

constexpr uint64_t loadedOutfit = 77;
constexpr uint32_t loadedVariant = 5;

PartListData lists[2];
PartListData::Entry entries[2][PartListData::most];
int32_t openLists;
bool canLoad;
std::vector<uint32_t> worn;
std::vector<uint32_t> loaded; /* to be put on */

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
    loaded.clear();
    for (uint32_t i = 0; i < list.count; i++) {
        loaded.push_back(list.entries[i].part);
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

/* Keeps its last call, and gives the player what was loaded. */
struct Wear {
    static inline int32_t count;
    static inline NativeSlot args[NativeCall::maxArguments];

    static void use() {
        count = 0;
        loaded.clear();
        test::put(natives::pedWear, run);
    }

  private:
    static void run(NativeContext *context) {
        count++;
        std::copy_n(context->args, context->argumentCount, args);
        if (!loaded.empty()) {
            worn = std::exchange(loaded, {});
        }
    }
};
using SaveParts = test::Recorded<menu::natives::characterSaveParts>;

/* The game with a player whose body can change. */
void startBody(const char *settings = nullptr, uint64_t model = FakeShapes::lucia, bool hasStoryBuilds = false) {
    test::start(settings);
    makeParts(hasStoryBuilds);
    makePerson(model);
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
}

void openBody() {
    startBody();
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

TEST(doesNotSaveTheBodyOfSomebodyElse) {
    openBody();
    test::put(
        addresses::outfitFind,
        +[](uint64_t model, uint32_t variant) { return detail::GameOutfit{.id = model, .variant = variant}; });
    test::press(buttons::circle);
    CHECK(test::choose("Model Changer"));
    CHECK(test::choose("Main Characters (2)"));
    CHECK(test::choose("Jason Duval"));
    test::frames(3);
    CHECK_EQUAL(Wear::count, 1);
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(test::choose("Body shape"));
    change("Muscle", buttons::padRight);
    CHECK_EQUAL(Wear::count, 2);
    test::frames(60);
    CHECK_EQUAL(SaveParts::count, 0);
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

/* The first press only asks. */
static void clearSlot() {
    CHECK(test::choose("Clear this slot"));
    CHECK(test::game.help.find("Press again to clear") != std::string::npos);
    CHECK(test::choose("Clear this slot"));
    CHECK_EQUAL(test::game.help, "The slot is empty now.");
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

    CHECK(test::choose("Save current body here"));
    CHECK(test::game.help.find("Press again to replace") != std::string::npos);
    clearSlot();
    test::frame();
    CHECK(test::shows("Empty"));
    CHECK(test::choose("Clear this slot"));
    CHECK_EQUAL(test::game.help, "This slot is empty.");
    CHECK(test::choose("Reset body"));
    test::frames(3);
}

TEST(namesASavedBody) {
    openBody();
    fake::Keyboard::use();
    CHECK(test::choose("Save current body here"));
    CHECK(test::choose("Name this slot"));
    fake::Keyboard::confirm("Summer");
    CHECK(test::shows(">Summer<"));
    clearSlot();
    CHECK(test::choose("Save current body here"));
    test::frame();
    CHECK(test::shows("For women"));
    clearSlot();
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
    clearSlot();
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
    clearSlot();
}

/* --- Ratings, from the pages of the characters ----------------------------------------------- */

constexpr const char *shreddedLucia = "muscle_rating_lucia=4\nfat_rating_lucia=1\n"; /* Max and Low */

TEST(wearsTheBuildOfTheChosenRatings) {
    startBody(shreddedLucia, FakeShapes::lucia, true);
    test::frames(5);
    CHECK_EQUAL(Wear::count, 1);
    CHECK(wears(luciaBuilds[5]) && !wears(wideBuild));
    CHECK(wears(shirt));
    CHECK_EQUAL(openLists, 0);

    test::frames(300); /* it stays, so nothing more is put on */
    CHECK_EQUAL(Wear::count, 1);

    worn = {shirt, luciaBuilds[0]}; /* the game made the body again */
    test::frames(100);
    CHECK_EQUAL(Wear::count, 2);
    CHECK(wears(luciaBuilds[5]) && !wears(luciaBuilds[0]));
    CHECK_EQUAL(SaveParts::count, 0); /* the save of the game keeps its own body */
    CHECK_EQUAL(openLists, 0);
}

TEST(ratingsKeepClothesThatChangeMeanwhile) {
    constexpr uint32_t newShirt = shirt + 1;
    startBody(shreddedLucia, FakeShapes::lucia, true);
    addPart(newShirt, shirts);
    canLoad = false;
    test::frames(5);
    CHECK_EQUAL(Wear::count, 0);
    worn = {newShirt, wideBuild}; /* while the new body loads */
    canLoad = true;
    test::frames(5);
    CHECK_EQUAL(Wear::count, 0);
    test::frames(100);
    CHECK_EQUAL(Wear::count, 1);
    CHECK(wears(newShirt) && wears(luciaBuilds[5]) && !wears(shirt));
    CHECK_EQUAL(openLists, 0);
}

TEST(bodyTypesShareBuilds) {
    startBody("muscle_rating_lucia=3\nfat_rating_lucia=4\n", FakeShapes::lucia, true); /* Overweight Muscular */
    test::frames(5);
    CHECK(wears(luciaBuilds[4]));
    startBody("muscle_rating_lucia=2\nfat_rating_lucia=2\n", FakeShapes::lucia, true); /* Average Athletic */
    test::frames(5);
    CHECK(wears(luciaBuilds[4]));
    startBody("muscle_rating_lucia=1\nfat_rating_lucia=4\n", FakeShapes::lucia, true); /* Overweight */
    test::frames(5);
    CHECK(wears(luciaBuilds[1]));
}

TEST(enhancedMuscleHasItsOwnBuildWhateverTheFat) {
    startBody("muscle_rating_lucia=5\nfat_rating_lucia=4\n", FakeShapes::lucia, true);
    test::frames(5);
    CHECK_EQUAL(Wear::count, 1);
    CHECK(wears(enhancedLucia) && !wears(wideBuild));
}

TEST(jasonHasNoEnhancedMuscle) {
    startBody("muscle_rating_jason=5\nfat_rating_jason=1\n", FakeShapes::jason, true);
    test::frames(200);
    CHECK(!wears(enhancedLucia));
    CHECK_EQUAL(openLists, 0);
}

TEST(oneRatingAloneWaitsForTheFitnessOfTheGame) {
    startBody("fat_rating_lucia=4\n", FakeShapes::lucia, true);
    test::frames(300);
    CHECK_EQUAL(Wear::count, 0); /* the other rating is the game's, and it is not known here */
    CHECK_EQUAL(openLists, 0);
}

TEST(eachCharacterHasTheirOwnRatings) {
    startBody("muscle_rating_jason=3\nfat_rating_jason=2\n", FakeShapes::lucia, true); /* Muscular */
    test::frames(200);
    CHECK_EQUAL(Wear::count, 0); /* the player is Lucia */
    makePerson(FakeShapes::jason);
    test::frames(5);
    CHECK_EQUAL(Wear::count, 1);
    CHECK(wears(jasonBuilds[8]));
}

TEST(ratingsLeaveAnotherModelAlone) {
    startBody(shreddedLucia, FakeShapes::lucia, true);
    test::frames(5);
    CHECK_EQUAL(Wear::count, 1);
    test::put(
        addresses::outfitFind,
        +[](uint64_t model, uint32_t variant) { return detail::GameOutfit{.id = model, .variant = variant}; });
    test::openMenu();
    CHECK(test::choose("Self Menu"));
    CHECK(test::choose("Player Model Menu"));
    CHECK(test::choose("Model Changer"));
    CHECK(test::choose("Main Characters (2)"));
    CHECK(test::choose("Jason Duval"));
    test::frames(3);
    CHECK_EQUAL(Wear::count, 2); /* the model */
    worn = {shirt, wideBuild};
    test::frames(300);
    CHECK_EQUAL(Wear::count, 2);
    CHECK(wears(wideBuild) && !wears(luciaBuilds[5]));
    CHECK_EQUAL(openLists, 0);
}

TEST(ratingsWaitForTheOwnBodyAfterAnotherModel) {
    startBody(shreddedLucia, FakeShapes::lucia, true);
    test::frames(5);
    test::put(
        addresses::outfitFind,
        +[](uint64_t model, uint32_t variant) { return detail::GameOutfit{.id = model, .variant = variant}; });
    test::openMenu();
    CHECK(test::choose("Self Menu"));
    CHECK(test::choose("Player Model Menu"));
    CHECK(test::choose("Model Changer"));
    CHECK(test::choose("Main Characters (2)"));
    CHECK(test::choose("Jason Duval"));
    test::frames(3);
    worn = {shirt, jasonBuilds[7]};
    test::frames(200);
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(test::choose("Back to my character"));
    test::frames(400); /* the game still shows the other body */
    CHECK(wears(jasonBuilds[7]) && !wears(luciaBuilds[5]));

    worn = {shirt, luciaBuilds[0]}; /* now it has changed it */
    test::frames(200);
    CHECK(wears(luciaBuilds[5]) && !wears(luciaBuilds[0]));
    CHECK_EQUAL(openLists, 0);
}

TEST(ratingsWorkAgainAfterLoadingASaveAsAnotherModel) {
    startBody(shreddedLucia, FakeShapes::lucia, true);
    test::frames(5);
    test::put(
        addresses::outfitFind,
        +[](uint64_t model, uint32_t variant) { return detail::GameOutfit{.id = model, .variant = variant}; });
    test::openMenu();
    CHECK(test::choose("Self Menu"));
    CHECK(test::choose("Player Model Menu"));
    CHECK(test::choose("Model Changer"));
    CHECK(test::choose("Main Characters (2)"));
    CHECK(test::choose("Jason Duval"));
    test::frames(3);
    worn = {shirt, jasonBuilds[7]};
    test::frames(200);
    /* The game makes the player anew, at first still as the other one, as it may after a death. */
    test::put(addresses::entityObject, +[](const Handle * /*entity*/) { return uintptr_t{0}; });
    test::frames(5);
    test::put(addresses::entityObject, fake::entityObject);
    test::frames(400);
    CHECK(wears(jasonBuilds[7]) && !wears(luciaBuilds[5]));

    worn = {shirt, luciaBuilds[0]};
    test::frames(200);
    CHECK(wears(luciaBuilds[5]) && !wears(luciaBuilds[0]));
    CHECK_EQUAL(openLists, 0);
}

/* Lucia as Jason, after the game has changed the body. */
void playAsJason() {
    startBody(nullptr, FakeShapes::lucia, true);
    test::put(natives::entityHealth, +[](NativeContext *context) { context->result[0].u = 100; });
    worn = {shirt, luciaBuilds[0], firstMuscle};
    test::frames(5);
    test::put(
        addresses::outfitFind,
        +[](uint64_t model, uint32_t variant) { return detail::GameOutfit{.id = model, .variant = variant}; });
    test::openMenu();
    CHECK(test::choose("Self Menu"));
    CHECK(test::choose("Player Model Menu"));
    CHECK(test::choose("Model Changer"));
    CHECK(test::choose("Main Characters (2)"));
    CHECK(test::choose("Jason Duval"));
    test::frames(3);
    worn = {shirt, jasonBuilds[7]};
    test::frames(100);
    Wear::count = 0;
}

void dressAsLucia() {
    worn = {shirt, luciaBuilds[0], firstMuscle, firstFat};
}

TEST(theChosenModelComesBackWhenTheGameDressesThePlayer) {
    playAsJason();
    test::frames(400);
    CHECK_EQUAL(Wear::count, 0);
    dressAsLucia();
    test::frames(40);
    CHECK_EQUAL(Wear::count, 0); /* the game may still be busy */
    test::frames(50);
    CHECK_EQUAL(Wear::count, 1);

    /* Not again and again when it does not work. */
    test::frames(600);
    CHECK_EQUAL(Wear::count, 1);
    worn = {shirt, jasonBuilds[7]};
    test::frames(60);
    dressAsLucia();
    test::frames(250);
    CHECK_EQUAL(Wear::count, 2);
    CHECK_EQUAL(openLists, 0);
}

TEST(theChosenModelWaitsWhileTheGameMovesThePlayer) {
    static bool hasControl;
    playAsJason();
    hasControl = false;
    test::put(
        menu::natives::playerHasControl, +[](NativeContext *context) { context->result[0].u = hasControl ? 1 : 0; });
    dressAsLucia();
    test::frames(600);
    CHECK_EQUAL(Wear::count, 0);
    hasControl = true;
    test::frames(250);
    CHECK_EQUAL(Wear::count, 1);
}

TEST(theStoryMayDressAPlayerWithoutAnotherModel) {
    startBody(nullptr, FakeShapes::lucia, true);
    test::put(natives::entityHealth, +[](NativeContext *context) { context->result[0].u = 100; });
    test::frames(100);
    for (const uint32_t clothes : {firstFat, firstFat + 1, firstFat + 2}) {
        worn = {shirt, luciaBuilds[0], clothes};
        test::frames(400);
        CHECK(wears(clothes));
    }
    CHECK_EQUAL(Wear::count, 0);
}

TEST(aDeathEndsTheChangeOnlyOnce) {
    static uint32_t health;
    playAsJason();
    health = 0;
    test::put(natives::entityHealth, +[](NativeContext *context) { context->result[0].u = health; });
    test::frames(10);
    dressAsLucia();
    health = 100;
    test::frames(100);
    CHECK_EQUAL(Wear::count, 0); /* what comes after a death decides */
    test::frames(600);
    CHECK_EQUAL(Wear::count, 1);
}

TEST(theOwnBodyStaysAfterGoingBack) {
    playAsJason();
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(test::choose("Back to my character"));
    test::frames(60);
    dressAsLucia();
    Wear::count = 0;
    test::frames(600);
    CHECK_EQUAL(Wear::count, 0);
}

TEST(aRatingGoesBeforeAnyBuildOfTheOwnBody) {
    startBody(shreddedLucia, FakeShapes::lucia, true);
    test::frames(5);
    worn = {shirt, otherBuild}; /* from Body shape */
    test::frames(200);
    CHECK(wears(luciaBuilds[5]) && !wears(otherBuild));
}

TEST(leavesTheBodyToTheGameWithoutARating) {
    startBody(nullptr, FakeShapes::lucia, true);
    test::frames(300);
    CHECK_EQUAL(Wear::count, 0);
    CHECK_EQUAL(openLists, 0);

    startBody(shreddedLucia, 0x1234, true); /* another model */
    test::frames(300);
    CHECK_EQUAL(Wear::count, 0);

    startBody(shreddedLucia); /* a game that does not have these builds */
    test::frames(300);
    CHECK_EQUAL(Wear::count, 0);
    CHECK_EQUAL(openLists, 0);
}

TEST(givesUpWhenTheGameDoesNotKeepTheBuild) {
    startBody(shreddedLucia, FakeShapes::lucia, true);
    test::put(
        menu::addresses::partListLoad, +[](uint32_t number, int32_t /*flags*/, menu::abi::PartListLoadOptions) {
            lists[number & 1U].outfit = loadedOutfit; /* loads, but the player keeps the old body */
            lists[number & 1U].variant = loadedVariant;
            return true;
        });
    test::frames(2000);
    CHECK_EQUAL(Wear::count, 3);
    CHECK_EQUAL(test::game.help, "The game does not keep the body of this rating.");
    CHECK_EQUAL(openLists, 0);
}

TEST(disablingAllModsGivesTheBodyBackToTheGame) {
    startBody(shreddedLucia, FakeShapes::lucia, true);
    test::frames(5);
    CHECK_EQUAL(Wear::count, 1);
    switchAllOff();
    worn = {shirt, luciaBuilds[0]};
    test::frames(200);
    CHECK_EQUAL(Wear::count, 1);
    test::openMenu();
    test::press(test::openCombo);
    CHECK(test::game.saved.find("muscle_rating_lucia=0\n") != std::string::npos);
    CHECK(test::game.saved.find("fat_rating_lucia=0\n") != std::string::npos);
}
