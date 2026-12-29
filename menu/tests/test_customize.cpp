#include "check.hpp"
#include "fake_car.hpp"
#include "fake_entities.hpp"
#include "fake_keyboard.hpp"
#include "recorded.hpp"

#include "common/natural_order.hpp"
#include "ol/ol.hpp"

#include <cstring>
#include <vector>

/* The Customize pages, with a car that has a few parts. */

using namespace ol;

namespace {

using Vehicles = test::FakeEntities<1>;
using LastVehicle = test::Recorded<natives::lastVehicle>;
using Add = test::Recorded<natives::vehiclePartAdd>;
using Remove = test::Recorded<natives::vehiclePartRemove>;

constexpr size_t kindField = 0x30;
constexpr size_t idField = 0x9c;
constexpr size_t archetypeField = 0x20;
constexpr size_t modelField = 0x60;
constexpr size_t lookParts = 0x304;

struct PartData {
    uint8_t unknown[0xc];
    PartSlot slot;
    uint32_t item;
    uint8_t unknown2[0x2c] = {};
    uint64_t kinds = 0;
};

struct Asset {
    uint8_t unknown1[0x10];
    const void *data;
    uint8_t unknown2;
    uint8_t isLoaded;
    uint8_t unknown3[2];
    uint32_t id;
};

struct Table {
    uint8_t unknown[0x14];
    uint32_t count;
    const uint32_t *places;
};

enum PartId : uint32_t {
    Engine1 = 10,
    Engine2 = 20,
    OnlyEngine = 30,
    Wing = 40,
    Frame = 50,
    Tint = 55,
    OtherFrame = 60,
    Size = 70,
    Shade = 80
};

/* The car wears the first ones. */
constexpr PartData data[] = {
    {.unknown = {}, .slot = PartSlot::Engine, .item = 0},      {.unknown = {}, .slot = PartSlot::Engine, .item = 0},
    {.unknown = {}, .slot = PartSlot::BoatEngine, .item = 0},  {.unknown = {}, .slot = PartSlot::Spoiler, .item = 0},
    {.unknown = {}, .slot = PartSlot::PlateFrame, .item = 0},  {.unknown = {}, .slot = PartSlot::WindowTint, .item = 0},
    {.unknown = {}, .slot = PartSlot::PlateFrame, .item = 0},  {.unknown = {}, .slot = PartSlot::RimSize, .item = 0},
    {.unknown = {}, .slot = PartSlot::WindowShade, .item = 0},
};
constexpr uint32_t ids[] = {Engine1, Engine2, OnlyEngine, Wing, Frame, Tint, OtherFrame, Size, Shade};
constexpr int32_t parts = count(ids);
constexpr uint32_t wornParts = 6;

Asset assets[parts];
uint32_t places[parts];
const Table partTable = {.unknown = {}, .count = parts, .places = places};
const Table noVariants = {.unknown = {}, .count = 0, .places = places};
const Table *partsPointer = &partTable;
const Table *variantsPointer = &noVariants;
auto assetMemory = reinterpret_cast<uintptr_t>(assets);

constexpr uint64_t model = 7;
alignas(8) uint8_t archetype[modelField + sizeof model];
alignas(8) uint8_t look[lookParts + 0x10];
const Asset *worn[parts];

void wearFirst(uint32_t count) {
    std::memcpy(look + lookParts, &count, sizeof count);
}

void openCustomize(bool withCar = true) {
    test::start();
    LastVehicle::use();
    Add::use();
    Remove::use();
    Vehicles::use(EntityKind::Vehicle);
    test::put(values::entityKind, kindField);
    test::put(values::entityId, idField);
    test::put(values::lookParts, lookParts);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeModel, modelField);
    test::put(addresses::vehicleParts, &partsPointer);
    test::put(addresses::vehicleVariants, &variantsPointer);
    test::put(addresses::assetMemory, &assetMemory);
    test::put(addresses::vehicleLook, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(look); });
    test::putRest(needs<Vehicle::partNeeds>);
    for (int32_t i = 0; i < parts; i++) {
        assets[i] = {.unknown1 = {}, .data = &data[i], .unknown2 = 0, .isLoaded = 1, .unknown3 = {}, .id = ids[i]};
        places[i] = static_cast<uint32_t>(static_cast<size_t>(i) * sizeof(Asset));
        worn[i] = &assets[i];
    }
    const void *list = static_cast<const void *>(worn);
    wearFirst(wornParts);
    std::memcpy(look + lookParts + 4, &list, sizeof list);
    if (withCar) {
        Vehicles::set(0, kindField, EntityKind::Vehicle);
        Vehicles::set(0, idField, 3U);
        std::memcpy(archetype + modelField, &model, sizeof model);
        Vehicles::set(0, archetypeField, static_cast<const uint8_t *>(archetype));
        LastVehicle::result = Vehicles::handle(0).lo;
    }
    test::openMenu();
    test::choose("Vehicle Menu");
    test::choose("Customize");
}

} // namespace

TEST(asksForAVehicleFirst) {
    openCustomize(false);
    CHECK(test::shows("Get in a vehicle first"));
}

TEST(showsOnlyWhatTheVehicleHas) {
    openCustomize();
    CHECK(test::shows("Performance"));
    CHECK(test::shows("Bodywork"));
    CHECK(test::shows("License plate"));
    CHECK(!test::shows("Interior"));

    test::choose("Performance");
    CHECK(test::shows("Engine"));
    CHECK(!test::shows("Transmission"));
    CHECK(!test::shows("Boat engine")); /* there is nothing to choose */
}

TEST(changesAPartInPlace) {
    openCustomize();
    test::choose("Performance");
    test::select("Engine");
    CHECK(test::shows("Engine 1"));
    test::press(buttons::padRight);
    CHECK_EQUAL(Remove::args[2].u, Engine1);
    CHECK_EQUAL(Add::args[2].u, Engine2);
    test::press(buttons::padRight); /* from the last one to none */
    CHECK_EQUAL(Remove::count, 2);
    CHECK_EQUAL(Add::count, 1);
}

TEST(showsWhatTheGameTookOff) {
    openCustomize();
    test::choose("Lights & Windows");
    CHECK(test::shows("Window tint 1"));
    test::select("Window shade");
    wearFirst(wornParts - 1); /* the game takes the tint off for a shade */
    test::press(buttons::padRight);
    CHECK_EQUAL(Add::args[2].u, Shade);
    CHECK(test::shows("Window shade 1"));
    CHECK(!test::shows("Window tint 1"));
}

TEST(hasASliderForSizes) {
    openCustomize();
    test::choose("Wheels");
    test::select("Rim size");
    test::press(buttons::padLeft); /* there is nothing below none */
    CHECK_EQUAL(Add::count, 0);
    test::press(buttons::padRight);
    CHECK_EQUAL(Add::args[2].u, Size);
}

TEST(showsThePartOfASlotOnItsRow) {
    openCustomize();
    test::choose("Bodywork");
    CHECK(test::shows(">Spoiler 1<"));
    wearFirst(0);
    test::frame();
    CHECK(!test::shows(">Spoiler 1<"));
    CHECK(test::shows(">None<"));
}

TEST(givesBackTheStandardPart) {
    test::start();
    FakeCar::use({{.id = 10, .slot = PartSlot::BrakeDiscs}, {.id = 20, .slot = PartSlot::BrakeDiscs}}, {10});
    test::putRest(needs<Vehicle::partNeeds>);
    test::openMenu();
    test::choose("Vehicle Menu");
    test::choose("Customize");
    test::choose("Parts of all vehicles");
    test::choose("Wheels");
    CHECK(test::select("Brake discs"));
    test::frame();
    CHECK(test::shows(">Standard<"));
    test::choose("Brake discs");
    test::choose("Brake discs 2");
    CHECK(FakeCar::wears(20) && !FakeCar::wears(10));
    test::choose("Standard");
    CHECK(FakeCar::wears(10) && !FakeCar::wears(20));
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::choose("Parts of all vehicles");
}

TEST(offersTheOnlyTyres) {
    test::start();
    constexpr auto tread = PartSlot{0x40665bb5};
    FakeCar::use({{.id = 10, .slot = PartSlot::TyreShape},
                  {.id = 20, .slot = PartSlot::Tyres},
                  {.id = 30, .slot = tread},
                  {.id = 40, .slot = tread}},
                 {10, 30});
    test::putRest(needs<Vehicle::partNeeds>);
    test::openMenu();
    test::choose("Vehicle Menu");
    test::choose("Customize");
    test::choose("Parts of all vehicles");
    test::choose("Wheels");
    CHECK(test::select("Tyres"));
    test::frame();
    CHECK(test::shows(">Standard<"));
    test::choose("Tyres");
    test::choose("Tyres 1");
    CHECK(FakeCar::wears(20) && FakeCar::wears(10));
    Player::current().vehicle().fit(partOf(40)); /* the game does so for new tyres */
    test::choose("Standard");
    CHECK(FakeCar::wears(30) && !FakeCar::wears(40));
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::choose("Parts of all vehicles");
}

TEST(takesAPartOffTheVehicle) {
    openCustomize();
    test::choose("Bodywork");
    test::choose("Spoiler (1)");
    test::choose("None");
    CHECK_EQUAL(Remove::args[2].u, Wing);
    CHECK_EQUAL(Add::count, 0);
}

TEST(canOfferThePartsOfAllVehicles) {
    openCustomize();
    test::choose("Parts of all vehicles");
    CHECK(test::shows("Interior"));
    test::choose("Performance");
    CHECK(test::shows("Transmission"));
    test::press(buttons::circle);
    test::choose("Parts of all vehicles");
    CHECK(!test::shows("Interior"));
}

TEST(savesTheCarWithItsParts) {
    openCustomize();
    test::press(buttons::circle);
    test::choose("Garage Menu");
    CHECK(test::shows("Empty"));
    test::choose("Save current car here");
    CHECK_EQUAL(test::game.message, "Vehicle saved.");
    test::press(test::openCombo);
    CHECK(test::game.saved.find("garage0=000007000000" /* the model */
                                "00000a00000k00000u00000E00000O00000T\n") != std::string::npos);
    CHECK(test::game.saved.find("garage1=\n") != std::string::npos);
}

TEST(namesASlotOfTheGarage) {
    openCustomize();
    fake::Keyboard::use();
    test::press(buttons::circle);
    test::choose("Garage Menu");
    test::choose("Save current car here");
    test::choose("Name this slot");
    fake::Keyboard::confirm("Sunday car");
    CHECK(test::shows(">Sunday car<"));
    test::select("Garage slot");
    test::press(buttons::padRight);
    CHECK(test::shows(">Empty<"));
    test::press(buttons::padLeft);
    test::choose("Name this slot");
    CHECK(fake::Keyboard::start == u"Sunday car");
    fake::Keyboard::confirm("");
    CHECK(!test::shows(">Sunday car<"));
    CHECK(!test::shows(">Empty<"));

    test::choose("Name this slot");
    fake::Keyboard::confirm("Caf\u00e9 racer");
    test::press(test::openCombo);
    CHECK(test::game.saved.find("garage_name0=Caf\u00e9 racer\n") != std::string::npos);
    test::openMenu();
    test::choose("Clear this slot");
    CHECK(test::shows("racer"));     /* the first press only asks */
    test::choose("Clear this slot"); /* its name goes too */
    test::choose("Save current car here");
    test::frame();
    CHECK(!test::shows("racer"));
}

TEST(asksBeforeASlotOfTheGarageChanges) {
    openCustomize();
    test::press(buttons::circle);
    test::choose("Garage Menu");
    test::choose("Save current car here");
    test::choose("Save current car here");
    CHECK(test::game.message.find("Press again to replace") != std::string::npos);
    test::choose("Save current car here");
    CHECK_EQUAL(test::game.message, "Vehicle saved.");

    test::choose("Clear this slot");
    CHECK(test::game.message.find("Press again to clear") != std::string::npos);
    CHECK(!test::shows("Empty"));

    /* The question was about the other slot. */
    test::select("Garage slot");
    test::press(buttons::padRight);
    test::choose("Clear this slot");
    CHECK_EQUAL(test::game.message, "This slot is empty.");
    test::choose("Save current car here");
    test::choose("Clear this slot");
    CHECK(test::game.message.find("Press again to clear") != std::string::npos);
    CHECK(!test::shows("Empty"));

    test::frames(200); /* too late */
    test::choose("Clear this slot");
    CHECK(!test::shows("Empty"));
    test::choose("Clear this slot");
    test::frame();
    CHECK(test::shows("Empty"));
}

TEST(sortsNumbersByTheirSize) {
    CHECK(comesBefore("Stage 2", "Stage 10"));
    CHECK(!comesBefore("Stage 10", "Stage 2"));
    CHECK(comesBefore("Size", "Size 1"));
    CHECK(comesBefore("Chrome", "Gold"));
    CHECK(!comesBefore("Gold", "Gold"));
}
