#include "check.hpp"
#include "fake_car.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <vector>

using namespace ol;

namespace {

using PedVehicle = test::Recorded<natives::pedVehicle>;
using Station = test::Recorded<menu::natives::radioStation>;

/* What the game reads of a request. */
struct Asked {
    uint32_t priority;
    uint32_t station;
    uint32_t power;
    bool inVehicle;
};

std::vector<Asked> asked;
uint64_t answer;

template <bool inVehicle> void record(NativeContext *context) {
    const auto word = [&](uintptr_t place) { return memory::read<uint32_t>(context->args[0].u + 8 + place); };
    CHECK_EQUAL(word(0x24), 0x01000001U);
    CHECK_EQUAL(word(0x14), word(0x18));
    asked.push_back({.priority = word(0), .station = word(4), .power = word(0x14), .inVehicle = inVehicle});
    context->result[0].u = answer;
}

void openRadio() {
    test::start();
    asked.clear();
    answer = 1;
    PedVehicle::use();
    Station::use();
    test::put(menu::natives::radioRequest, record<true>);
    test::put(menu::natives::headphonesRequest, record<false>);
    Station::result = 2;
    test::openMenu();
    CHECK(test::choose("Misc Menu"));
    CHECK(test::choose("Radio Menu"));
}

} // namespace

TEST(tunesTheHeadphonesOnFoot) {
    openRadio();
    CHECK(test::choose("Station"));
    CHECK_EQUAL(asked.size(), 1U);
    CHECK_EQUAL(asked[0].station, 0x5869fb39U);
    CHECK_EQUAL(asked[0].priority, 4U);
    CHECK_EQUAL(asked[0].power, 1U);
    CHECK(!asked[0].inVehicle);
}

TEST(goesThroughTheStationsInAVehicle) {
    openRadio();
    FakeCar::use({}, {});
    Station::result = 0;
    CHECK(test::choose("Previous station"));
    CHECK_EQUAL(asked.back().station, 0xacbc6409U);
    CHECK(asked.back().inVehicle);
    Station::result = 21;
    CHECK(test::choose("Next station"));
    CHECK_EQUAL(asked.back().station, 0xf3992334U);
    CHECK(test::choose("Radio off"));
    CHECK_EQUAL(asked.back().station, 0U);
    CHECK_EQUAL(asked.back().power, 2U);
}

TEST(saysWhenThereIsNoRadio) {
    openRadio();
    answer = 0;
    CHECK(test::choose("Radio off"));
    CHECK_EQUAL(test::game.help, "There is no radio to use now.");
}
