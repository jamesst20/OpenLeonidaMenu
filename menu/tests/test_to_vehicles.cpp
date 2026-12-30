#include "check.hpp"
#include "common/bring_vehicle.hpp"
#include "fake_entities.hpp"
#include "fake_marks.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "vehicle/owned.hpp"

#include "ol/ol.hpp"

#include <array>

using namespace ol;

namespace {

using Enter = test::Recorded<natives::pedIntoVehicle>;
using Place = test::Recorded<natives::entitySetPosition>;
using RayStart = test::Recorded<natives::rayStart>;
using Spin = test::Recorded<natives::entitySpin>;
using Cars = test::FakeEntities<3>;

constexpr size_t placeField = 0x70;
constexpr size_t archetypeField = 0x20;
constexpr size_t rightField = 0x40;
constexpr size_t modelField = 0x60;
constexpr size_t seatsField = 0x84;
constexpr size_t layoutField = 0x10;
constexpr size_t layoutSeats = 0x8;

alignas(8) uint8_t riders[0x100];
alignas(8) uint8_t layout[0x10];
alignas(8) uint8_t data[0x40];
alignas(8) uint8_t archetypes[3][0x80];

Vec3 north(float distance) {
    return fake::playerPosition + Vec3{.y = distance};
}

void putCar(int32_t slot, const Vec3 &place, VehicleKind kind) {
    const VehicleModel model = vehiclesOf(kind)[0].model;
    const void *archetype = archetypes[slot];
    std::memcpy(archetypes[slot] + modelField, &model, sizeof model);
    Cars::set(slot, fake::kindField, EntityKind::Vehicle);
    Cars::set(slot, placeField, place);
    Cars::set(slot, archetypeField, archetype);
}

void openPage() {
    test::start();
    Enter::use();
    Place::use();
    FakeMarks::use();
    Cars::use(EntityKind::Vehicle);
    std::memset(riders, 0xff, sizeof riders);
    const void *itsLayout = layout;
    std::memcpy(data + layoutField, &itsLayout, sizeof itsLayout);
    layout[layoutSeats] = 4;
    test::put(values::entityPlace, placeField);
    test::put(values::entityRight, rightField);
    test::put(values::entityCell, 0x7c);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeModel, modelField);
    test::put(values::vehicleSeats, seatsField);
    test::put(values::vehicleLayout, layoutField);
    test::put(values::layoutSeats, layoutSeats);
    test::put(addresses::vehicleRiders, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(riders); });
    test::put(addresses::vehicleData, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(data); });
    test::put(natives::surfaceHeight, +[](NativeContext *context) { context->result[0].u = 1; });
    test::putRest(needs<Player::teleportNeeds, Person::enterNeeds>);
    test::openMenu();
    CHECK(rows::choose("Teleport"));
}

/* The list of the vehicles that Jason and Lucia own. The game has more in it than what matters here. */
class FakeOwned {
  public:
    static void use() {
        list_.count = 0;
        test::put(menu::addresses::ownedVehicles, &pointer_);
    }

    static void add(uint32_t id, uint32_t user, uint32_t garage, uint32_t nameKey) {
        uint8_t *const definition = definitions_[list_.count];
        uint8_t *const vehicle = vehicles_[list_.count++];
        std::memcpy(definition + 0x8, &nameKey, sizeof nameKey);
        std::memcpy(vehicle + 0x38, &definition, sizeof definition);
        std::memcpy(vehicle + 0x58, &user, sizeof user);
        std::memcpy(vehicle + 0x5c, &id, sizeof id);
        std::memcpy(vehicle + 0x70, &garage, sizeof garage);
    }

  private:
    struct Header {
        const void *vehicles;
        uint32_t stride;
        uint32_t room;
        uint32_t count;
    };

    alignas(8) static inline uint8_t vehicles_[8][0x88];
    alignas(8) static inline uint8_t definitions_[8][0x10];
    static inline Header list_ = {.vehicles = vehicles_, .stride = 0x88, .room = 8, .count = 0};
    static inline const void *pointer_ = &list_;
};

/* What a script knows about the vehicles in use, somewhere in its memory. */
class FakeScripts {
  public:
    static void use() {
        std::memset(words_, 0, sizeof words_);
        test::put(menu::addresses::scriptMemory, &place_);
    }

    static void add(uint32_t user, uint32_t id, const Vec3 &position) {
        uint8_t *const start = reinterpret_cast<uint8_t *>(words_) + 0x4ff8;
        std::memcpy(start, &user, sizeof user);
        std::memcpy(start + 0xc, &id, sizeof id);
        std::memcpy(start + 0xa0, &position, sizeof position);
    }

    /* What delivers vehicles, and what is saved of it. Returns the two counts of the free ones. */
    static std::array<uint32_t *, 2> addDeliveries(uint32_t count) {
        static const uint64_t classes[2][3] = {{0, 0, 0x2051f5e3c2e1b958}, {0, 0, 0x56363ce79c66fa4c}};
        uint64_t *const service = words_ + 0x1100;
        uint64_t *const saved = words_ + 0x1300;
        service[0] = reinterpret_cast<uint64_t>(classes[0]);
        service[5] = reinterpret_cast<uint64_t>(saved);
        saved[0] = reinterpret_cast<uint64_t>(classes[1]);
        saved[3] = reinterpret_cast<uint64_t>(service);
        const std::array counts = {reinterpret_cast<uint32_t *>(service + 0x22),
                                   reinterpret_cast<uint32_t *>(saved + 2)};
        *counts[0] = count;
        *counts[1] = count;
        return counts;
    }

  private:
    struct Place {
        const void *start;
        uint8_t unknown[0x30];
        uint64_t size;
    };

    static inline uint64_t words_[0x8000];
    static inline Place place_ = {.start = words_, .unknown = {}, .size = sizeof words_};
};

/* Something that rays meet when they end further north than this. */
struct FakeWall {
    static inline float distance;

    static void use(float itsDistance) {
        distance = itsDistance;
        RayStart::use();
        test::put(
            natives::rayResult, +[](NativeContext *context) {
                const int32_t hit = RayStart::argument<Vec3>(2).y - fake::playerPosition.y > distance ? 1 : 0;
                std::memcpy(context->args[1].p, &hit, sizeof hit);
                context->result[0].u = 2;
            });
    }
};

void openOwned(const char *way) {
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("My vehicles"));
    CHECK(rows::choose("Owned in the game"));
    for (int32_t i = 0; i < 2 && !test::shows(way); i++) {
        test::press(buttons::padRight);
    }
    CHECK(test::shows(way));
}

} // namespace

TEST(entersTheNearestVehicleOfAType) {
    openPage();
    putCar(0, north(5.0F), VehicleKind::Super);
    putCar(1, north(50.0F), VehicleKind::Boat);
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Nearest vehicle"));
    CHECK_EQUAL(Enter::args[2].u, Cars::handle(0).lo);
    CHECK(rows::select("Nearest of a kind"));
    for (int32_t i = 0; i < vehicleKinds && !test::shows("Boat"); i++) {
        test::press(buttons::padRight);
    }
    CHECK(rows::choose("Nearest vehicle"));
    CHECK_EQUAL(Enter::args[2].u, Cars::handle(1).lo);
}

TEST(goesToAPersonalVehicleAndGetsInOnceItIsThere) {
    openPage();
    FakeMarks::put(1, markStyles::personalVehicle, 0, north(2000.0F));
    CHECK(rows::choose("Vehicles"));
    CHECK(test::shows("1: 2000 m"));
    CHECK(rows::choose("Personal vehicle"));
    test::frames(20);
    CHECK_EQUAL(Place::count, 1);
    CHECK_EQUAL(Enter::count, 0);
    putCar(2, north(2001.0F), VehicleKind::Sedan);
    test::frames(5);
    CHECK_EQUAL(Enter::count, 1);
    CHECK_EQUAL(Enter::args[2].u, Cars::handle(2).lo);
}

TEST(saysWhenThereIsNoPersonalVehicle) {
    openPage();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Personal vehicle"));
    CHECK(test::game.message.find("no personal vehicle") != std::string::npos);
}

TEST(listsTheVehiclesOfTheGame) {
    constexpr uint32_t jason = 0x072b3ff4;
    constexpr uint32_t lost = 0xffffffff;
    openPage();
    test::press(buttons::circle);
    FakeOwned::use();
    const VehicleInfo &sedan = vehiclesOf(VehicleKind::Sedan)[0];
    FakeOwned::add(1, jason, 0, 10);
    FakeOwned::add(2, 0, 20, sedan.textKey);
    FakeOwned::add(3, lost, 30, 30);
    const auto owned = ownedVehicles();
    CHECK_EQUAL(owned.size(), 2);
    CHECK_EQUAL(owned[0].user, jason);
    CHECK(!owned[0].isInGarage);
    CHECK(owned[1].isInGarage);
    CHECK_EQUAL(std::string(nameOf(owned[1])), sedan.englishName);
}

TEST(goesToAVehicleOfTheGameOrBringsIt) {
    openPage();
    test::press(buttons::circle);
    FakeOwned::use();
    FakeScripts::use();
    test::putRest(needs<ownedVehiclesNeeds, bringVehicleNeeds>);
    FakeMarks::put(1, markStyles::personalVehicle, 0, north(2000.0F));
    openOwned("Go to it");
    CHECK(test::shows("Vehicle, 2000 m"));
    FakeMarks::put(1, markStyles::personalVehicle, 0, north(1500.0F));
    test::frames(16);
    CHECK(test::shows("Vehicle, 1500 m"));
    FakeMarks::put(1, markStyles::personalVehicle, 0, north(2000.0F));
    test::press(buttons::padDown);
    test::press(buttons::cross);
    test::frames(20);
    CHECK_EQUAL(Place::count, 1);

    test::press(buttons::padUp);
    test::press(buttons::padRight);
    test::press(buttons::padDown);
    putCar(2, north(2000.0F), VehicleKind::Sedan);
    test::press(buttons::cross);
    CHECK_EQUAL(Place::count, 2);
    CHECK_EQUAL(Place::args[0].u, Cars::handle(2).lo);
}

TEST(fetchesAVehicleThatTheGameDoesNotName) {
    openPage();
    test::press(buttons::circle);
    FakeOwned::use();
    FakeScripts::use();
    test::putRest(needs<ownedVehiclesNeeds, bringVehicleNeeds>);
    FakeMarks::put(1, markStyles::personalVehicle, 0, north(2000.0F));
    test::put(natives::entityHealth, +[](NativeContext *context) { context->result[0].i = 200; });
    openOwned("Bring it to me");
    test::press(buttons::padDown);
    test::press(buttons::cross);
    test::frames(20);
    CHECK_EQUAL(Place::count, 1);
    CHECK_EQUAL(Enter::count, 0);

    putCar(2, north(2006.0F), VehicleKind::Sedan); /* pushed away from its mark */
    test::frames(5);
    CHECK_EQUAL(Enter::count, 1);
    CHECK_EQUAL(Enter::args[2].u, Cars::handle(2).lo);

    static const Handle inside = Cars::handle(2);
    test::put(
        natives::pedVehicle, +[](NativeContext *context) {
            context->result[0].u = inside.lo;
            context->result[1].u = inside.hi;
        });
    test::frames(25);
    CHECK_EQUAL(Place::count, 2);
    CHECK_EQUAL(Place::args[0].u, inside.lo);
}

TEST(findsAVehicleAgainThatGotAnotherMark) {
    openPage();
    test::press(buttons::circle);
    FakeOwned::use();
    FakeScripts::use();
    test::putRest(needs<ownedVehiclesNeeds, bringVehicleNeeds>);
    FakeMarks::put(1, markStyles::personalVehicle, 0, north(2000.0F));
    openOwned("Go to it");
    FakeMarks::use();
    FakeMarks::put(3, markStyles::personalVehicle, 0, north(700.0F));
    test::frames(16);
    CHECK(test::shows("Vehicle, 700 m"));
    CHECK(!test::shows("Vehicle, 2000 m"));
}

TEST(knowsWhichVehicleIsWhichFromFarAway) {
    constexpr uint32_t lucia = 0xd058819f;
    const VehicleInfo &sedan = vehiclesOf(VehicleKind::Sedan)[0];
    openPage();
    test::press(buttons::circle);
    FakeOwned::use();
    FakeOwned::add(1, lucia, 0, sedan.textKey);
    FakeScripts::use();
    FakeScripts::add(lucia, 1, north(2000.0F));
    test::putRest(needs<ownedVehiclesNeeds, bringVehicleNeeds>);
    FakeMarks::put(1, markStyles::personalVehicle, 0, north(2001.0F));
    FakeMarks::put(2, markStyles::personalVehicle, 0, north(3000.0F));
    openOwned("Bring it to me");
    CHECK(test::shows((std::string(sedan.englishName) + " (Lucia), 2001 m").c_str()));
    CHECK(test::shows("Vehicle, 3000 m"));

    putCar(0, north(2001.0F), VehicleKind::Boat);
    putCar(1, north(2003.0F), VehicleKind::Sedan);
    test::press(buttons::padDown);
    test::press(buttons::cross);
    CHECK_EQUAL(Place::count, 1);
    CHECK_EQUAL(Place::args[0].u, Cars::handle(1).lo);
}

TEST(bringsAVehicleToAFreePlace) {
    openPage();
    test::putRest(needs<bringVehicleNeeds>);
    putCar(0, north(2000.0F), VehicleKind::Sedan);
    const Vehicle car = Entity(Cars::handle(0)).asVehicle();

    FakeWall::use(100.0F);
    bringVehicle(car);
    CHECK_EQUAL(Place::count, 1);
    CHECK_EQUAL(Place::argument<Vec3>(2).y, north(5.0F).y);

    FakeWall::use(4.0F);
    bringVehicle(car);
    CHECK_EQUAL(Place::count, 2);
    CHECK_EQUAL(Place::argument<Vec3>(2).y, fake::playerPosition.y);
    CHECK(Place::argument<Vec3>(2).x != fake::playerPosition.x);

    FakeWall::use(-1000.0F);
    bringVehicle(car);
    test::frames(2);
    CHECK_EQUAL(Place::count, 2);
    CHECK(test::game.message.find("no room") != std::string::npos);
}

TEST(standsAFallenVehicleUp) {
    constexpr Vec3 up = {.z = 1.0F};
    constexpr Vec3 east = {.x = 1.0F};
    constexpr Vec3 northwards = {.y = 1.0F};
    openPage();
    test::putRest(needs<bringVehicleNeeds>);
    FakeWall::use(100.0F);
    putCar(0, north(2000.0F), VehicleKind::Sedan);
    Cars::set(0, fake::forwardField, northwards);
    Cars::set(0, rightField, east);
    const Vehicle car = Entity(Cars::handle(0)).asVehicle();
    Spin::use();
    bringVehicle(car);
    test::frames(3);
    const int32_t standing = Spin::count;

    Cars::set(0, rightField, up);
    bringVehicle(car);
    test::frames(3);
    CHECK(Spin::count > standing + 1);
}

TEST(callsAVehicleOutOfTheGarage) {
    constexpr uint32_t lucia = 0xd058819f;
    static int32_t orders;
    static uint32_t event;
    static uint32_t order[8];
    const VehicleInfo &sedan = vehiclesOf(VehicleKind::Sedan)[0];
    openPage();
    test::press(buttons::circle);
    FakeOwned::use();
    FakeOwned::add(7, lucia, 0x1234, sedan.textKey);
    FakeScripts::use();
    const auto counts = FakeScripts::addDeliveries(0);
    orders = 0;
    test::put(
        menu::addresses::scriptEvent, +[](uint32_t itsEvent, const void *data, uint32_t size) {
            orders++;
            event = itsEvent;
            CHECK_EQUAL(size, sizeof order);
            std::memcpy(order, data, sizeof order);
        });
    test::putRest(needs<ownedVehiclesNeeds, bringVehicleNeeds>);
    openOwned("Go to it");
    test::frames(5);
    CHECK(rows::choose(sedan.englishName));
    CHECK_EQUAL(orders, 1);
    CHECK_EQUAL(event, 0x8ae82c70U);
    CHECK_EQUAL(order[0], 7U);
    CHECK_EQUAL(order[1], lucia);
    CHECK_EQUAL(order[2] | (static_cast<uint64_t>(order[3]) << 32), static_cast<uint64_t>(sedan.model));
    CHECK_EQUAL(order[6], 0U);

    uint32_t *const state = counts[0] - ((0x110 - 0x68) / sizeof(uint32_t));
    *state = 0x1003;
    CHECK(rows::choose(sedan.englishName));
    CHECK_EQUAL(orders, 1);
    *state = 1;
    FakeOwned::use(); /* it left the garage */
    test::frames(20);
    CHECK(test::shows("The garage is empty"));
}

TEST(freeDeliveriesNeverRunOut) {
    openPage();
    test::press(buttons::circle);
    FakeScripts::use();
    const auto counts = FakeScripts::addDeliveries(3);
    test::frames(5);
    CHECK_EQUAL(*counts[0], 3U);
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Infinite Scooter Bros credits"));
    test::frames(10);
    CHECK_EQUAL(*counts[0], 0U);
    CHECK_EQUAL(*counts[1], 0U);
    *counts[0] = 1;
    *counts[1] = 1;
    test::frames(2);
    CHECK_EQUAL(*counts[0], 0U);
    CHECK_EQUAL(*counts[1], 0U);
}
