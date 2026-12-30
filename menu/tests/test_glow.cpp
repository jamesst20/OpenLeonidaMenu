#include "misc/misc.hpp"

#include "common/glow.hpp"

#include "check.hpp"
#include "fake_street.hpp"
#include "recorded.hpp"

#include <array>
#include <cstring>
#include <set>

/* "Glow through walls" on the ESP page, and that the game gets everything back. */

using namespace ol;

namespace {

using Street = FakeStreet;
using Occluded = test::Recorded<menu::natives::entityOccluded>;

constexpr uint32_t focusEffect = 0x0ccbb65b;
constexpr uint32_t glowEffect = 0x7cf6f87b;
constexpr uint32_t firstLayer = 0x000000ff;
constexpr uint32_t whiteLight = 0xffe5e5e5;  /* 0xF2F2F2, with less of what is not full */
constexpr uint32_t redLight = 0xff1010ff;    /* 0xFF4040 */
constexpr uint32_t animalLight = 0xff3ac421; /* 0x5CE07A */
constexpr int32_t settle = 8;                /* frames until everything that was asked for is done */

/* Only for colours whose parts are 0 or full, because the others get darker. */
constexpr uint32_t lightOf(uint32_t color) {
    return 0xFF000000U | (color >> 16U) | (color & 0xFF00U) | ((color & 0xFFU) << 16U);
}

template <typename T, size_t size> void set(std::array<uint8_t, size> &bytes, size_t place, const T &value) {
    std::memcpy(bytes.data() + place, &value, sizeof value);
}

template <typename T, size_t size> T get(const std::array<uint8_t, size> &bytes, size_t place) {
    T value;
    std::memcpy(&value, bytes.data() + place, sizeof value);
    return value;
}

/* What the game draws each of the street with: one thing that has nothing to do with it, and the one with the mask. */
class Drawings {
  public:
    static void add(int32_t slot) {
        Drawing &drawing = all[static_cast<size_t>(slot)];
        drawing = {};
        set(drawing.other, 0x10, uint32_t{3});
        set(drawing.mask, 0x10, uint32_t{9});
        drawing.things = {drawing.other.data(), drawing.mask.data()};
        set(drawing.head, 0x1c, uint32_t{2});
        set(drawing.head, 0x20, drawing.things.data());
        set(drawing.head, 0x2d, uint8_t{1});
        Street::Entities::set(slot, 0x28, drawing.head.data());
    }

    static uint32_t layers(int32_t slot) { return get<uint32_t>(mask(slot), 0x2c); }
    static uint8_t throughWalls(int32_t slot) { return get<uint8_t>(mask(slot), 0x22); }
    static uint16_t others(int32_t slot) { return get<uint16_t>(mask(slot), 0x1c); }

    static void put(int32_t slot, uint32_t colors, uint16_t others, uint8_t throughWalls) {
        set(mask(slot), 0x2c, colors);
        set(mask(slot), 0x1c, others);
        set(mask(slot), 0x22, throughWalls);
    }

    /* As the game does it. */
    static void write(uintptr_t object, const float *amounts, bool /*isForAttached*/, float throughWalls) {
        const auto byteOf = [](float amount) { return static_cast<uint32_t>(std::min(amount, 1.0F) * 255.0F); };
        writes++;
        for (int32_t slot = 0; slot < Street::size; slot++) {
            if (Street::Entities::object(slot) == object) {
                put(slot,
                    byteOf(amounts[0]) | (byteOf(amounts[1]) << 8U) | (byteOf(amounts[2]) << 16U) |
                        (byteOf(amounts[3]) << 24U),
                    static_cast<uint16_t>(byteOf(amounts[4]) | (byteOf(amounts[5]) << 8U)),
                    static_cast<uint8_t>(byteOf(throughWalls)));
            }
        }
    }

    static inline int32_t writes;

  private:
    struct Drawing {
        alignas(8) std::array<uint8_t, 0x40> head;
        alignas(8) std::array<uint8_t, 0x40> other;
        alignas(8) std::array<uint8_t, 0x40> mask;
        std::array<const uint8_t *, 2> things;
    };

    static std::array<uint8_t, 0x40> &mask(int32_t slot) { return all[static_cast<size_t>(slot)].mask; }

    static inline std::array<Drawing, Street::size> all;
};

/* The effect, with a part for each of the four colours and three others. */
class Effects {
  public:
    static constexpr int32_t partCount = 7;

    static void use() {
        constexpr std::array<uint32_t, 5> layerMasks = {6, 2, 3, 4, 5};
        playing.clear();
        users = {};
        for (size_t i = 0; i < layerMasks.size(); i++) {
            set(layers, (i * 0x38) + 0x8, layerMasks.at(i));
            set(layers, (i * 0x38) + 0xd, static_cast<uint8_t>(i > 1 ? 1 : 0));
            set(layers, (i * 0x38) + 0x10, firstColor + static_cast<uint32_t>(i));
            set(layers, (i * 0x38) + 0x14, 1.0F);
            setPart(i, 1, static_cast<uint32_t>(i), 1.0F);
        }
        setPart(5, 0, 0, 0.5F);
        setPart(6, 5, 0, 1.0F);
        set(other, 0, focusEffect);
        set(glow, 0, glowEffect);
        set(glow, 0x28, static_cast<uint32_t>(layerMasks.size()));
        set(glow, 0x30, layers.data());
        set(glow, 0x11c, uint32_t{partCount});
        set(glow, 0x120, parts.data());
        records = {{{.effect = other.data(), .unknown = {}}, {.effect = glow.data(), .unknown = {}}}};
        table = {.records = records.data(), .size = 2};
        test::put(menu::addresses::pictureEffects, &table);
        test::put(menu::addresses::entityMasksUsed, users.data());
        test::put(
            menu::natives::pictureEffectOn,
            +[](NativeContext *context) { context->result[0].u = playing.contains(context->args[0].u) ? 1 : 0; });
        test::put(
            menu::natives::pictureEffectStart, +[](NativeContext *context) { playing.insert(context->args[0].u); });
        test::put(menu::natives::pictureEffectStop, +[](NativeContext *context) { playing.erase(context->args[0].u); });
        test::put(menu::natives::entityMasksOn, +[](NativeContext * /*context*/) { users[1] = 1; });
        test::put(menu::natives::entityMasksOff, +[](NativeContext * /*context*/) { users[1] = 0; });
    }

    static float strength(size_t part) { return get<float>(parts, (part * 0x80) + 0x24); }

    /* Of the layer for the byte `index` of a mask. */
    static uint32_t color(size_t index) { return get<uint32_t>(layers, ((index + 1) * 0x38) + 0x10); }
    static float brightness(size_t index) { return get<float>(layers, ((index + 1) * 0x38) + 0x14); }
    static bool isPlain(size_t index) { return get<uint8_t>(layers, ((index + 1) * 0x38) + 0xd) != 0; }

    /* The colour somebody is painted with, or 0 when it is not exactly one. */
    static uint32_t colorOf(int32_t slot) {
        for (size_t i = 0; i < 4; i++) {
            if (Drawings::layers(slot) == 0xFFU << (i * 8U)) {
                return isPlain(i) ? color(i) : 0;
            }
        }
        return 0;
    }

    /* Whether the effect does what it does in the game without a menu. */
    static bool areAsBefore() {
        for (size_t i = 0; i < 4; i++) {
            if (color(i) != firstColor + i + 1 || brightness(i) != 1.0F || isPlain(i) != (i > 0)) {
                return false;
            }
        }
        return strength(0) == 1.0F && strength(1) == 1.0F && strength(5) == 0.5F && strength(6) == 1.0F;
    }

    static bool isOn() { return playing.contains(glowEffect); }

    static inline std::set<uint64_t> playing;
    static inline std::array<uint8_t, 2> users; /* the game, scripts */

  private:
    static constexpr uint32_t firstColor = 0xFF102030;

    struct Record {
        const uint8_t *effect;
        std::array<uint8_t, 0x28> unknown;
    };

    struct Table {
        const Record *records;
        uint16_t size;
    };

    static void setPart(size_t part, uint32_t kind, uint32_t place, float strength) {
        set(parts, (part * 0x80) + 0x24, strength);
        set(parts, (part * 0x80) + 0x68, place);
        set(parts, (part * 0x80) + 0x6c, kind);
    }

    alignas(8) static inline std::array<uint8_t, 5 * size_t{0x38}> layers;
    alignas(8) static inline std::array<uint8_t, partCount * size_t{0x80}> parts;
    alignas(8) static inline std::array<uint8_t, 0x140> glow;
    alignas(8) static inline std::array<uint8_t, 0x140> other;
    static inline std::array<Record, 2> records;
    static inline Table table;
};

/* How things hang on each other, by the number of the entity. */
struct Attachment {
    uint8_t unknown[0x18];
    uintptr_t first;
    uintptr_t next;
};

std::array<Attachment, Street::size> attachments;

int32_t addPerson(float east) {
    Street::addPerson(fake::playerPosition + Vec3{.x = east});
    Drawings::add(Street::next - 1);
    return Street::next - 1;
}

void start(const char *settings) {
    test::start(settings);
    Street::use();
    Street::Entities::listAs(EntityKind::Person);
    Effects::use();
    Occluded::use();
    Drawings::writes = 0;
    attachments = {};
    test::put(menu::addresses::entityMask, Drawings::write);
    test::put(
        menu::addresses::entityAttachment, +[](uint32_t number) {
            return number < attachments.size() ? reinterpret_cast<uintptr_t>(&attachments.at(number)) : 0;
        });
}

constexpr const char *people = "esp_people=1\nesp_boxes=0\nesp_labels=0\nesp_glow=1";

bool isUntouched(int32_t slot) {
    return Drawings::layers(slot) == 0 && Drawings::others(slot) == 0 && Drawings::throughWalls(slot) == 0;
}

bool isAllGivenBack() {
    return Effects::areAsBefore() && !Effects::isOn() && Effects::users[1] == 0;
}

} // namespace

TEST(peopleGlow) {
    start(people);
    const int32_t person = addPerson(5.0F);
    test::frames(settle);
    CHECK_EQUAL(Drawings::layers(person), firstLayer);
    CHECK_EQUAL(Drawings::throughWalls(person), 255);
    CHECK(Effects::isOn());
    CHECK_EQUAL(Effects::users[1], 1);
    CHECK_EQUAL(Effects::colorOf(person), whiteLight);
    CHECK(Effects::brightness(0) > 1.0F);
    CHECK_EQUAL(Effects::strength(0), 0.0F); /* only the four colours are left */
    CHECK_EQUAL(Effects::strength(1), 1.0F);
    CHECK_EQUAL(Effects::strength(4), 1.0F);
    CHECK_EQUAL(Effects::strength(5), 0.0F);
    CHECK_EQUAL(Effects::strength(6), 0.0F);
    CHECK_EQUAL(Drawings::writes, 1);
}

TEST(theyGlowInTheChosenColour) {
    start("esp_people=1\nesp_glow=1\nesp_color=3");
    const int32_t person = addPerson(5.0F);
    test::frames(settle);
    CHECK_EQUAL(Effects::colorOf(person), redLight);
}

TEST(eachKindHasItsColour) {
    alignas(8) static constexpr std::array<uint8_t, 0x80> animalArchetype = {};
    start("esp_people=1\nesp_animals=1\nesp_glow=1");
    const int32_t person = addPerson(5.0F);
    const int32_t animal = addPerson(6.0F);
    Street::Entities::set(animal, 0x20, animalArchetype.data());
    test::frames(settle);
    CHECK_EQUAL(Effects::colorOf(person), whiteLight);
    CHECK_EQUAL(Effects::colorOf(animal), animalLight);
}

/* More colours than there are layers, so each has to become free again. */
TEST(aColourCanChangeWhileItGlows) {
    start("");
    Glow glow;
    const int32_t person = addPerson(5.0F);
    for (const uint32_t color : {0xFF0000U, 0x00FF00U, 0x0000FFU, 0xFFFFFFU, 0xFFFF00U, 0xFF00FFU, 0xFF0000U}) {
        for (int32_t i = 0; i < settle; i++) {
            glow.show(Street::person(person), color, false);
            glow.update();
            test::frame();
        }
        CHECK_EQUAL(Effects::colorOf(person), lightOf(color));
    }
}

/* Small steps, as while the player picks a colour, and not only when it has become quite another one. */
TEST(aColourFollowsSmallSteps) {
    start("");
    Glow glow;
    const int32_t person = addPerson(5.0F);
    const auto glowFor = [&](uint32_t color, int32_t frames) {
        for (int32_t i = 0; i < frames; i++) {
            glow.show(Street::person(person), color, false);
            glow.update();
            test::frame();
        }
        return Effects::colorOf(person);
    };
    uint32_t color = 0xFF0000;
    uint32_t shown = glowFor(color, settle);
    for (int32_t i = 0; i < 5; i++) {
        color -= 0x080000;
        const uint32_t next = glowFor(color, 2);
        CHECK(next < shown);
        shown = next;
    }
}

/* All of them change at once, and nobody may wait for a layer that somebody else keeps. */
TEST(fourColoursCanChangeToFourOthers) {
    constexpr std::array<uint32_t, 8> colors = {0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF,
                                                0xFFFF00, 0xFF00FF, 0x00FFFF, 0x000000};
    start("");
    Glow glow;
    std::array<int32_t, 4> all = {};
    for (int32_t &person : all) {
        person = addPerson(5.0F);
    }
    for (const size_t first : {size_t{0}, size_t{4}, size_t{0}}) {
        for (int32_t i = 0; i < settle; i++) {
            for (size_t k = 0; k < all.size(); k++) {
                glow.show(Street::person(all.at(k)), colors.at(first + k), false);
            }
            glow.update();
            test::frame();
        }
        for (size_t k = 0; k < all.size(); k++) {
            CHECK_EQUAL(Effects::colorOf(all.at(k)), lightOf(colors.at(first + k)));
        }
    }
}

/* The fifth one is not painted wrongly, and it gets its colour as soon as one is free. */
TEST(aFifthColourWaits) {
    constexpr std::array<uint32_t, 5> colors = {0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF, 0xFFFF00};
    start("");
    Glow glow;
    std::array<int32_t, 5> all = {};
    for (int32_t &person : all) {
        person = addPerson(5.0F);
    }
    const auto showFrom = [&](size_t first) {
        for (int32_t i = 0; i < settle; i++) {
            for (size_t k = first; k < all.size(); k++) {
                glow.show(Street::person(all.at(k)), colors.at(k), false);
            }
            glow.update();
            test::frame();
        }
    };
    showFrom(0);
    CHECK(isUntouched(all[4]));
    showFrom(1);
    CHECK(isUntouched(all[0]));
    CHECK_EQUAL(Effects::colorOf(all[4]), lightOf(0xFFFF00));
}

TEST(nobodyGlowsUnlessAsked) {
    start("esp_people=1");
    const int32_t person = addPerson(5.0F);
    test::frames(settle);
    CHECK_EQUAL(Drawings::writes, 0);
    CHECK(isUntouched(person));
    CHECK(isAllGivenBack());
}

TEST(theGameGetsAGlowBackWhenItIsSwitchedOff) {
    start(people);
    const int32_t person = addPerson(5.0F);
    Drawings::put(person, 0x01ff8000, 0x40ff, 200);
    test::frames(settle);
    CHECK_EQUAL(Drawings::layers(person), firstLayer);
    CHECK_EQUAL(Drawings::others(person), 0);
    for (int32_t i = 0; i < settle; i++) {
        espFeature.stop();
        test::frame();
    }
    CHECK(espFeature.stop());
    CHECK_EQUAL(Drawings::layers(person), 0x01ff8000U);
    CHECK_EQUAL(Drawings::others(person), 0x40ff);
    CHECK_EQUAL(Drawings::throughWalls(person), 200);
    CHECK(isAllGivenBack());
}

TEST(whoLeavesTheRangeStopsToGlow) {
    start(people);
    const int32_t stays = addPerson(5.0F);
    const int32_t leaves = addPerson(6.0F);
    test::frames(settle);
    CHECK_EQUAL(Drawings::layers(leaves), firstLayer);
    Street::place(leaves, fake::playerPosition + Vec3{.x = 500.0F});
    test::frames(settle);
    CHECK(isUntouched(leaves));
    CHECK_EQUAL(Drawings::layers(stays), firstLayer);
}

TEST(nothingIsWrittenToWhoIsGone) {
    start(people);
    const int32_t person = addPerson(5.0F);
    test::frames(settle);
    const int32_t writes = Drawings::writes;
    CHECK(Street::person(person).remove());
    test::frames(settle);
    CHECK_EQUAL(Drawings::writes, writes);
    CHECK(isAllGivenBack());
}

TEST(theGlowRestsDuringFocus) {
    start(people);
    const int32_t person = addPerson(5.0F);
    test::frames(settle);
    Effects::playing.insert(focusEffect);
    test::frames(settle);
    CHECK(isUntouched(person));
    CHECK(isAllGivenBack());
    Effects::playing.clear();
    Effects::users[0] = 1;
    test::frames(settle);
    CHECK(isAllGivenBack());
    Effects::users[0] = 0;
    test::frames(settle);
    CHECK_EQUAL(Drawings::layers(person), firstLayer);
}

/* What the game marks meanwhile is its own. */
TEST(aMaskOfTheGameStays) {
    constexpr uint32_t mark = 0x005900bf;
    start(people);
    const int32_t person = addPerson(5.0F);
    test::frames(settle);
    Effects::playing.insert(focusEffect);
    Drawings::put(person, mark, 0, 0);
    test::frames(settle);
    CHECK_EQUAL(Drawings::layers(person), mark);
}

TEST(theSwitchOfAMissionStaysOn) {
    start(people);
    const int32_t person = addPerson(5.0F);
    Effects::users[1] = 1;
    test::frames(settle);
    CHECK(isUntouched(person));
    CHECK(!Effects::isOn());
    CHECK_EQUAL(Effects::users[1], 1);
}

TEST(theirWeaponGlowsToo) {
    start(people);
    const int32_t person = addPerson(5.0F);
    const int32_t weapon = addPerson(5.0F);
    Street::Entities::set(weapon, 0x30, EntityKind::Object);
    attachments.at(static_cast<size_t>(person)).first = Street::Entities::object(weapon);
    test::frames(settle);
    CHECK_EQUAL(Drawings::layers(weapon), firstLayer);
    attachments.at(static_cast<size_t>(person)).first = 0; /* dropped */
    test::frames(settle);
    CHECK(isUntouched(weapon));
    CHECK_EQUAL(Drawings::layers(person), firstLayer);
}

TEST(whoCanBeSeenDoesNotGlow) {
    start("esp_people=1\nesp_glow=1\nesp_glow_hidden=1");
    const int32_t person = addPerson(5.0F);
    test::frames(settle);
    CHECK(isUntouched(person));
    Occluded::result = 1;
    test::frames(settle);
    CHECK_EQUAL(Drawings::layers(person), firstLayer);
    Occluded::result = 0;
    test::frames(settle);
    CHECK(isUntouched(person));
}

TEST(anotherEffectIsLeftAlone) {
    start(people);
    const int32_t person = addPerson(5.0F);
    Effects::playing.insert(glowEffect); /* a script plays it */
    test::frames(settle);
    CHECK(isUntouched(person));
    CHECK(Effects::isOn());
    CHECK(Effects::areAsBefore());
}
