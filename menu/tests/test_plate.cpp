#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_keyboard.hpp"
#include "fake_script.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "vehicle/crowd.hpp"
#include "vehicle/personal.hpp"
#include "vehicle/plate.hpp"

/* The license plate, the personal vehicle and driving through others. */

using namespace ol;

namespace {

using Cars = test::FakeEntities<3>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using AddMark = test::Recorded<menu::natives::markAddFor>;
using Keep = test::Recorded<natives::entityKeep>;
using RemoveMark = test::Recorded<menu::natives::markRemove>;
using PassThrough = test::Recorded<menu::natives::entityPassThrough>;
using PassThroughNone = test::Recorded<menu::natives::entityPassThroughNone>;

constexpr size_t idField = 0x9c;

template <size_t size> struct Block {
    alignas(8) uint8_t bytes[size] = {};

    template <typename T> void set(size_t place, const T &value) { std::memcpy(bytes + place, &value, sizeof value); }

    /* Its address as a number, since the blocks are of many kinds. */
    [[nodiscard]] uintptr_t address(size_t place = 0) const { return reinterpret_cast<uintptr_t>(bytes + place); }
};

Block<0x10> data;
Block<0x30> owner;
Block<0x850> drawing;
Block<0x10> groups;
Block<0xa0> group;
Block<0x200> piece;
Block<0x20> kind;
Block<0x20> font;
Block<0x60> fontData;

/* A car with one piece that shows a plate, with digits from 0, letters from 10 and 63 for a space. */
void openMenuInCar() {
    test::start();
    PedVehicle::use();
    AddMark::use();
    RemoveMark::use();
    PassThrough::use();
    PassThroughNone::use();
    Cars::use(EntityKind::Vehicle);
    test::put(values::entityId, idField);
    test::put(menu::addresses::vehicleDrawing, +[](uint32_t /*number*/) { return data.address(); });
    data.set(8, owner.address() | 2U);
    owner.set(0x28, drawing.address());
    drawing.set(0x844, 1U);
    drawing.set(0x848, groups.address());
    groups.set(0, group.address());
    group.set(0x9b, uint8_t{2});
    group.set(0x14, 1U);
    group.set(0x18, piece.address());
    piece.set(0, kind.address(0x18));
    piece.set(0x1d0, font.address());
    piece.set(0x1e8, uint64_t{0});
    kind.set(4, 9);
    font.set(0x10, fontData.address());
    fontData.set(0x18, uint16_t{1});
    constexpr uint8_t firstGlyphs[] = {0, 10, 0, 63};
    fontData.set(0x54, firstGlyphs);
    for (int32_t i = 0; i < 3; i++) {
        Cars::set(i, idField, static_cast<uint32_t>(i));
    }
    PedVehicle::result = Cars::handle(0).lo;
    Keep::use();
    fake::MainScript::use();
    test::putRest(needs<personalNeeds, noContactNeeds>);
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
}

} // namespace

TEST(writesInTheMiddleOfThePlate) {
    openMenuInCar();
    CHECK(plate::write(Player::current().vehicle(), "AB 1"));
    uint32_t glyphs[2];
    std::memcpy(glyphs, piece.bytes + 0x1e8, sizeof glyphs);
    CHECK_EQUAL(glyphs[0], 0x3f3f0a0bU);
    CHECK_EQUAL(glyphs[1], 0x3f013f3fU);

    group.set(0x9b, uint8_t{0});
    CHECK(!plate::write(Player::current().vehicle(), "AB 1"));
}

TEST(writesWhatThePlayerTypes) {
    const auto shown = [] {
        std::string text;
        for (int32_t half = 0; half < 2; half++) {
            uint32_t glyphs = 0;
            std::memcpy(&glyphs, piece.bytes + 0x1e8 + (half * 4), sizeof glyphs);
            for (int32_t i = 3; i >= 0; i--) {
                const auto glyph = static_cast<char>((glyphs >> (static_cast<uint32_t>(i) * 8U)) & 0xffU);
                text += glyph == 63 ? '_' : static_cast<char>(glyph < 10 ? '0' + glyph : 'A' + glyph - 10);
            }
        }
        return text;
    };
    openMenuInCar();
    fake::Keyboard::use();
    CHECK(rows::choose("Write my own plate"));
    CHECK(fake::Keyboard::title == u"License plate");
    fake::Keyboard::confirm("zi\u00e9-06 and more");
    CHECK_EQUAL(shown(), "ZI__06_A");
    CHECK(rows::choose("Write my own plate"));
    CHECK(fake::Keyboard::start == u"ZI  06 A");
    fake::Keyboard::confirm("vice");
    CHECK_EQUAL(shown(), "__VICE__");
    test::press(test::openCombo);
    CHECK(test::game.saved.find("own_plate=VICE\n") != std::string::npos);
}

TEST(marksThePersonalVehicle) {
    openMenuInCar();
    AddMark::result = 7;
    CHECK(rows::choose("Make this my personal vehicle"));
    CHECK_EQUAL(AddMark::args[1].u, Cars::handle(0).lo);
    CHECK_EQUAL(RemoveMark::count, 0);
    CHECK_EQUAL(Keep::args[0].u, Cars::handle(0).lo);

    const int32_t before = Keep::count;
    test::frames(60);
    CHECK(Keep::count > before); /* the game may have taken it back */

    CHECK(rows::choose("Forget my personal vehicle"));
    CHECK_EQUAL(RemoveMark::count, 1);
    const int32_t after = Keep::count;
    test::frames(60);
    CHECK_EQUAL(Keep::count, after);
}

TEST(endsDrivingThroughOthersFromAnEarlierStart) {
    openMenuInCar();
    test::frames(10);
    CHECK_EQUAL(PassThroughNone::count, 1);
    CHECK_EQUAL(PassThroughNone::args[0].u, Cars::handle(0).lo);
    CHECK_EQUAL(PassThrough::count, 0);
}

TEST(drivesThroughOthersUntilItIsOff) {
    openMenuInCar();
    CHECK(rows::choose("Boost, jump & fly"));
    CHECK(rows::choose("Drive through vehicles"));
    test::frames(5);
    CHECK(PassThrough::count > 0);
    CHECK_EQUAL(PassThrough::args[0].u, Cars::handle(0).lo);
    CHECK(PassThrough::args[2].u != Cars::handle(0).lo);
    CHECK_EQUAL(PassThrough::args[4].u, 0U); /* it lasts until it is ended */

    static int32_t pairs;
    pairs = 0;
    test::put(menu::natives::entityPassThrough, +[](NativeContext * /*context*/) { pairs++; });
    test::put(menu::natives::entityPassThroughNone, +[](NativeContext * /*context*/) { pairs = 0; });
    test::frames(5);
    CHECK(pairs > 0);
    CHECK(rows::choose("Drive through vehicles"));
    test::frames(10);
    CHECK_EQUAL(pairs, 0);
}
