#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

/* What happens to a vehicle when the player gets in. */

using namespace ol;

namespace {

using Cars = test::FakeEntities<2>;
using VehicleOf = test::Recorded<natives::pedVehicle>;
using Fix = test::Recorded<natives::vehicleFixAll>;
using Fuel = test::Recorded<natives::vehicleSetFuel>;
using Wash = test::Recorded<natives::vehicleWash>;

void start(const char *settings) {
    test::start(settings);
    Cars::use(EntityKind::Vehicle);
    VehicleOf::use();
    Fix::use();
    Fuel::use();
    Wash::use();
    test::putRest(needs<Vehicle::repairNeeds>);
    test::frames(3);
}

void getIn(int32_t car) {
    VehicleOf::result = Cars::handle(car).lo;
    test::frames(3);
}

} // namespace

TEST(caresForAVehicleOnEntering) {
    start("repair_on_entering=1\nfill_on_entering=1\nwash_on_entering=1\n");
    CHECK_EQUAL(Fix::count, 0);
    getIn(0);
    CHECK_EQUAL(Fix::count, 1);
    CHECK_EQUAL(Fix::args[0].u, Cars::handle(0).lo);
    CHECK_EQUAL(Fuel::count, 1);
    CHECK_EQUAL(Fuel::args[2].f, 1.0F);
    CHECK_EQUAL(Wash::count, 1);
    test::frames(100); /* once for each time */
    CHECK_EQUAL(Fix::count, 1);

    getIn(1);
    CHECK_EQUAL(Fix::count, 2);
    CHECK_EQUAL(Wash::args[0].u, Cars::handle(1).lo);
}

TEST(leavesAVehicleAsItIsOnEntering) {
    start("");
    getIn(0);
    CHECK_EQUAL(Fix::count, 0);
    CHECK_EQUAL(Fuel::count, 0);
    CHECK_EQUAL(Wash::count, 0);

    start("wash_on_entering=1\n");
    getIn(0);
    CHECK_EQUAL(Fix::count, 0);
    CHECK_EQUAL(Wash::count, 1);
}
