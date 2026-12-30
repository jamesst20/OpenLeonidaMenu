#include "check.hpp"
#include "fake_road.hpp"
#include "groups.hpp"
#include "rows.hpp"

#include "teleport/teleport.hpp"

/* Vehicles come down where they have room. */

using namespace ol;

namespace {

using Road = FakeRoad;
using Street = FakeStreet;

void start(const char *settings = nullptr) {
    test::start(settings);
    Road::use();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            constexpr float height = Road::groundHeight;
            std::memcpy(context->args[3].p, &height, sizeof height);
            context->result[0].u = 1;
        });
    test::put(
        natives::entitySetPosition, +[](NativeContext *context) {
            const Vehicle vehicle(Handle{.lo = context->args[0].u, .hi = 1});
            Vec3 place;
            std::memcpy(&place, &context->args[2], sizeof place);
            vehicle.setPosition(place);
        });
    test::putRest(needs<Player::teleportNeeds, vehicleRoomNeeds, vehicleNeeds>);
}

} // namespace

TEST(aCarGoesNextToAMarkThatIsTaken) {
    constexpr Vec3 mark = {.x = 300.0F, .y = 50.0F, .z = Road::groundHeight};
    const auto goThere = [&mark] {
        const Vehicle car = Road::addCar(VehicleModel::None, Road::car);
        Street::sit(Player::current(), car, seats::driver);
        CHECK(teleportToMark(mark));
        test::frames(100);
        return (car.position() - mark).horizontalLength();
    };
    start();
    CHECK(goThere() < 0.01F);

    start();
    Road::walls.push_back({.min = mark - Vec3{.x = 1.0F, .y = 1.0F}, .max = mark + Vec3{1.0F, 1.0F, 20.0F}});
    const float distance = goThere();
    CHECK(distance > 2.0F);
    CHECK(distance < 10.0F);
}

TEST(aNewCarDoesNotFallThroughTheGround) {
    start("spawn_clean=0\n");
    Road::addCar(VehicleModel::None, Road::car);
    const Vehicle car(Street::person(Street::next).handle());
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("All vehicles"));
    CHECK(rows::choose(labelOf(groupOf(VehicleKind::Coupe)).c_str()));
    CHECK(rows::choose(groupOf(VehicleKind::Coupe).entries[0].name));
    test::frames(20);
    CHECK(Street::isIn(Player::current(), car, seats::driver));
    car.setPosition(car.position() - Vec3{.z = 12.0F});
    car.setVelocity({.z = -10.0F});
    test::frame();
    CHECK(car.position().z > Road::groundHeight);
    CHECK_EQUAL(car.velocity().z, 0.0F);
}
