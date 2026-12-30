#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_pictures.hpp"
#include "groups.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "vehicle/performance.hpp"
#include "vehicle/speedometer.hpp"
#include "vehicle/vehicle.hpp"

#include "core/preview.hpp"
#include "ol/ol.hpp"

#include <cstring>

/* The bars beside a list of vehicles. The game knows three models here, and only the car is in the world. */

using namespace ol;

namespace {

using Cars = test::FakeEntities<1>;
using LastVehicle = test::Recorded<natives::lastVehicle>;
using PedVehicle = test::Recorded<natives::pedVehicle>;

constexpr float mph = 0.44704F;

constexpr size_t idField = 0x9c;
constexpr size_t archetypeField = 0x20;
constexpr size_t modelField = 0x60;
constexpr size_t kindField = 0x30;

/* Only what stands for the kind of a section, since the menu compares nothing but the address. */
int kinds[4];

template <size_t size> struct Section {
    const void *kind;
    uint8_t data[size - sizeof(void *)] = {};

    template <typename T> void put(size_t place, const T &value) {
        std::memcpy(data + place - sizeof(void *), &value, sizeof value);
    }
};

struct CurvePoint {
    float turns;
    float torque;
    uint32_t unknown[3] = {};
};

struct Drive {
    float topSpeed;
    float torque;
    float mass;
    float brakes;
    float grip;
};

/* What the game drives a vehicle with. */
struct Handling {
    CurvePoint points[2] = {{.turns = 1000.0F, .torque = 1.0F}, {.turns = 6000.0F, .torque = 0.5F}};
    Section<0x30> curve = {.kind = nullptr};
    Section<0x40> body = {.kind = &kinds[0]};
    Section<0x40> engine = {.kind = &kinds[1]};
    Section<0x200> gears = {.kind = &kinds[2]};
    Section<0x210> wheels = {.kind = &kinds[3]};
    float axles[2][0xd] = {};
    const void *sections[4] = {&body, &engine, &gears, &wheels};
    Section<0x20> record = {.kind = nullptr};  /* of a model */
    Section<0x30> vehicle = {.kind = nullptr}; /* of one in the world */

    void set(const Drive &drive) {
        curve.put(0x20, static_cast<const void *>(points));
        curve.put(0x28, uint16_t{2});
        body.put(0x8, drive.mass);
        engine.put(0x10, static_cast<const void *>(&curve));
        engine.put(0x20, drive.torque);
        gears.put(0x9c, drive.topSpeed);
        wheels.put(0xb4, drive.brakes);
        wheels.put(0x1f8, static_cast<const void *>(axles));
        wheels.put(0x200, uint16_t{2});
        axles[0][9] = drive.grip;
        axles[1][9] = drive.grip + 0.2F;
        record.put(0x14, uint32_t{4});
        record.put(0x18, static_cast<const void *>(sections));
        vehicle.put(0x24, uint32_t{4});
        vehicle.put(0x28, static_cast<const void *>(sections));
    }
};

struct Model {
    uint8_t unknown[0x3c8];
    int16_t handling;
};

constexpr int32_t modelCount = 3;
constexpr VehicleModel car = VehicleModel::Banshee;
Handling handlings[modelCount + 1]; /* the last one is that of the car in the world */
Model models[modelCount];
uint64_t modelHashes[modelCount];
uint32_t modelPlaces[modelCount];
const Model *modelInfos[modelCount + 1];
const void *handlingRecords[modelCount + 1];

struct ModelTable {
    uint32_t unknown1 = 0;
    uint32_t buckets = 1; /* the table starts here */
    uint32_t unknown2 = 0;
    uint32_t count = modelCount;
    const uint64_t *hashes = modelHashes;
    uint64_t unknown3 = 0;
    const uint32_t *places = modelPlaces;
    uint8_t unknown4[0x38] = {};
} modelTable;

struct ModelList {
    const Model *const *start = modelInfos;
    uint32_t stride = sizeof(void *);
    uint32_t room = modelCount + 1;
} modelList;

struct HandlingList {
    const void *const *start = handlingRecords;
    uint16_t count = modelCount + 1;
} handlingList;

alignas(8) uint8_t archetype[0x80];

void addModel(int32_t index, VehicleModel model, const Drive &drive) {
    handlings[index].set(drive);
    models[index].handling = static_cast<int16_t>(index + 1);
    modelHashes[index] = static_cast<uint64_t>(model);
    modelPlaces[index] = static_cast<uint32_t>(index + 1);
    modelInfos[index + 1] = &models[index];
    handlingRecords[index + 1] = &handlings[index].record;
}

/* 324 watts per kilogram are the most of all, and here the engine has them at 6000 turns per minute. */
constexpr float bestTorque = 324.0F * 1000.0F / (0.5F * 6000.0F * 2.0F * pi / 60.0F);

void useModels(VehicleModel other) {
    addModel(0, car,
             {.topSpeed = 100.0F * mph, .torque = bestTorque / 4.0F, .mass = 1000.0F, .brakes = 0.35F, .grip = 1.835F});
    addModel(1, other,
             {.topSpeed = 300.0F * mph, .torque = bestTorque * 16.0F, .mass = 32000.0F, .brakes = 5.0F, .grip = 2.67F});
    addModel(2, VehicleModel::Speeder700GT,
             {.topSpeed = 100.0F, .torque = 100.0F, .mass = 1000.0F, .brakes = 1.0F, .grip = 1.0F});
    test::put(addresses::modelTable, &modelTable.buckets);
    test::put(addresses::modelList, &modelList);
    test::put(menu::addresses::handlingList, &handlingList);
    test::put(menu::addresses::handlingBody, &kinds[0]);
    test::put(menu::addresses::handlingEngine, &kinds[1]);
    test::put(menu::addresses::handlingGears, &kinds[2]);
    test::put(menu::addresses::handlingWheels, &kinds[3]);
    test::put(menu::values::modelHandling, offsetof(Model, handling));
}

/* A car with a better engine than others of its model. */
void putCarInWorld() {
    const auto model = static_cast<uint64_t>(car);
    const void *const type = archetype;
    handlings[modelCount].set(
        {.topSpeed = 200.0F * mph, .torque = bestTorque, .mass = 1000.0F, .brakes = 0.7F, .grip = 2.67F});
    std::memcpy(archetype + modelField, &model, sizeof model);
    LastVehicle::use();
    PedVehicle::use();
    Cars::use(EntityKind::Vehicle);
    Cars::set(0, archetypeField, type);
    Cars::set(0, kindField, EntityKind::Vehicle);
    LastVehicle::result = Cars::handle(0).lo;
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeModel, modelField);
    test::put(values::entityKind, kindField);
    test::put(values::entityId, idField);
    test::put(
        menu::addresses::vehicleHandling,
        +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&handlings[modelCount].vehicle); });
}

/* On the page with all groups. */
void selectVehicle(VehicleModel model) {
    const VehicleInfo &info = *infoOf(model);
    CHECK(test::choose(labelOf(groupOf(info.kind)).c_str()));
    CHECK(test::select(nameOf(info)));
}

bool isNear(float value, float wanted) {
    return __builtin_fabsf(value - wanted) < 0.002F;
}

} // namespace

TEST(knowsHowWellAModelDrives) {
    test::start();
    useModels(VehicleModel::PhantomCustom81);
    const Performance usual = Performance::of(car);
    CHECK(isNear(usual.topSpeed, 90.0F * mph)); /* what its gears are made for */
    CHECK(isNear(usual.acceleration, 0.5F));
    CHECK(isNear(usual.braking, 0.5F));
    CHECK(isNear(usual.handling, 0.5F));

    const Performance heavy = Performance::of(VehicleModel::PhantomCustom81);
    CHECK(isNear(heavy.topSpeed, 300.0F * mph));
    CHECK(isNear(heavy.acceleration, 0.7071F));
    CHECK_EQUAL(heavy.braking, 1.0F); /* never more */
    CHECK(isNear(heavy.handling, 0.5F));
    CHECK(!Performance::of(VehicleModel::Bus));
}

TEST(aModelWithoutHandlingHasNoNumbers) {
    test::start();
    useModels(VehicleModel::PhantomCustom81);
    models[0].handling = -1;
    CHECK(!Performance::of(car));
    models[0].handling = modelCount + 1;
    CHECK(!Performance::of(car));
    models[0].handling = 1;
    CHECK(Performance::of(car));
    handlings[0].sections[1] = nullptr; /* such as a trailer */
    CHECK(!Performance::of(car));
    handlings[0].sections[1] = &handlings[0].engine;
}

TEST(theListOfVehiclesShowsHowWellTheyDrive) {
    test::start();
    useModels(VehicleModel::PhantomCustom81);
    test::openMenu();
    CHECK(rows::choose("All vehicles"));
    selectVehicle(car);
    CHECK(isPreviewVisible());
    CHECK(test::shows(">Top speed<"));
    CHECK(test::shows(">144 km/h<"));
    CHECK(test::shows(">Acceleration<"));
    CHECK_EQUAL(pictureFacts().barCount, 4);
    CHECK_EQUAL(std::string(pictureFacts().caption), nameOf(infoOf(car)->kind));

    speedometer::unit = 2;
    test::frame();
    CHECK(test::shows(">90 mph<"));
    speedometer::unit = 0;

    test::press(buttons::circle);
    selectVehicle(VehicleModel::Speeder700GT);
    CHECK_EQUAL(pictureFacts().barCount, 0); /* it has no wheels */
    CHECK_EQUAL(std::string(pictureFacts().caption), nameOf(VehicleKind::Boat));
}

TEST(aVehicleInTheWorldShowsItsOwnNumbers) {
    test::start();
    useModels(VehicleModel::PhantomCustom81);
    putCarInWorld();
    test::openMenu();
    CHECK(rows::select("Bring my last vehicle"));
    CHECK(test::shows(">Top speed<"));
    CHECK(test::shows(">289 km/h<"));
    CHECK_EQUAL(std::string(pictureFacts().bars[1].value), "100");
    CHECK(rows::select("Saved vehicles"));
    CHECK(!isPreviewVisible());
}
