#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <vector>

/* The parts of vehicles, from tables like the game's. */

using namespace ol;

namespace {

using Entities = test::FakeEntities<2>;
using Add = test::Recorded<natives::vehiclePartAdd>;
using Remove = test::Recorded<natives::vehiclePartRemove>;

constexpr size_t numberField = 0x9c;
constexpr size_t kindField = 0x30;
constexpr size_t archetypeField = 0x20;
constexpr size_t modelField = 0x60;
constexpr size_t lookParts = 0x304;

constexpr uint64_t ownModel = 0xabcdef0123;
constexpr uint64_t otherModel = 0x99;

struct PartData {
    uint8_t unknown[0xc];
    PartSlot slot;
    uint32_t item;
    uint8_t unknown2[0x2c] = {};
    uint64_t kinds = 0;
};

struct VariantData {
    uint8_t unknown[0x20];
    uint32_t count;
    uint32_t capacity;
    const uint32_t *parts;
};

struct Asset {
    uint8_t unknown1[0x10];
    const void *data;
    uint8_t unknown2;
    uint8_t isLoaded;
    uint8_t unknown3[2];
    uint32_t id;
    uint8_t unknown4[8];
    uint64_t model; /* of a variant */
};

struct Table {
    uint8_t unknown[0x14];
    uint32_t count;
    const uint32_t *places;
};

enum PartId : uint32_t { Stock = 10, Sport = 20, Race = 30, Wing = 40, Missing = 50, Foreign = 60 };

constexpr uint32_t wingItem = 0x500;

/* Four parts for the car, one that is not loaded, and one that only another model has. */
struct FakeParts {
    PartData data[6] = {
        {.unknown = {}, .slot = PartSlot::Engine, .item = 0},
        {.unknown = {}, .slot = PartSlot::Engine, .item = 0},
        {.unknown = {}, .slot = PartSlot::Engine, .item = 0},
        {.unknown = {}, .slot = PartSlot::Spoiler, .item = wingItem, .unknown2 = {}, .kinds = 0x800},
        {.unknown = {}, .slot = PartSlot::Spoiler, .item = 0},
        {.unknown = {}, .slot = PartSlot::Spoiler, .item = 0},
    };
    uint32_t ids[6] = {Stock, Sport, Race, Wing, Missing, Foreign};

    uint32_t looks[3][3] = {{Stock, Sport, Wing}, {Sport, Race, Missing}, {Foreign, Foreign, Foreign}};
    VariantData variantData[3] = {};

    Asset assets[9] = {}; /* the parts, then the variants */
    uint32_t partPlaces[6] = {};
    uint32_t variantPlaces[3] = {};
    Table parts = {.unknown = {}, .count = 6, .places = partPlaces};
    Table variants = {.unknown = {}, .count = 3, .places = variantPlaces};
    const Table *partsPointer = &parts;
    const Table *variantsPointer = &variants;
    uintptr_t memory = reinterpret_cast<uintptr_t>(assets);

    FakeParts() {
        for (uint32_t i = 0; i < 6; i++) {
            assets[i].data = &data[i];
            assets[i].isLoaded = ids[i] == Missing ? 0 : 1;
            assets[i].id = ids[i];
            partPlaces[i] = i * static_cast<uint32_t>(sizeof(Asset));
        }
        for (uint32_t i = 0; i < 3; i++) {
            variantData[i] = {.unknown = {}, .count = 3, .capacity = 3, .parts = looks[i]};
            Asset &variant = assets[6 + i];
            variant.data = &variantData[i];
            variant.isLoaded = 1;
            variant.id = 100 + i;
            variant.model = i < 2 ? ownModel : otherModel;
            variantPlaces[i] = (6 + i) * static_cast<uint32_t>(sizeof(Asset));
        }
        test::put(addresses::vehicleParts, &partsPointer);
        test::put(addresses::vehicleVariants, &variantsPointer);
        test::put(addresses::assetMemory, &memory);
    }
};

/* What the car wears. */
alignas(8) uint8_t look[lookParts + 0x10];
std::vector<const Asset *> worn;

void wear(std::initializer_list<const Asset *> parts) {
    worn = parts;
    const auto count = static_cast<uint32_t>(worn.size());
    const void *list = worn.data();
    memcpy(look + lookParts, &count, sizeof count);
    memcpy(look + lookParts + 4, &list, sizeof list);
}

Vehicle startWithCar() {
    static uint8_t archetype[modelField + 8];
    test::start();
    Entities::use(EntityKind::Vehicle);
    Add::use();
    Remove::use();
    test::put(values::entityId, numberField);
    test::put(values::entityKind, kindField);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeModel, modelField);
    test::put(values::lookParts, lookParts);
    test::put(
        addresses::vehicleLook,
        +[](uint32_t number) { return number == 7 ? reinterpret_cast<uintptr_t>(look) : uintptr_t{0}; });
    memcpy(archetype + modelField, &ownModel, sizeof ownModel);
    Entities::set(0, kindField, EntityKind::Vehicle);
    Entities::set(0, numberField, 7U);
    Entities::set(0, archetypeField, static_cast<uint8_t *>(archetype));
    wear({});
    return Entities::entity(0).asVehicle();
}

std::vector<uint32_t> idsOf(List<VehiclePart> parts) {
    std::vector<uint32_t> ids;
    for (const VehiclePart &part : parts) {
        ids.push_back(part.id);
    }
    std::ranges::sort(ids);
    return ids;
}

} // namespace

TEST(findsAPart) {
    startWithCar();
    const FakeParts game;
    CHECK(partOf(Wing).slot == PartSlot::Spoiler);
    CHECK_EQUAL(partOf(Wing).item, wingItem);
    CHECK_EQUAL(partOf(Wing).kinds, 0x800);
    CHECK(partOf(Stock) && partOf(Foreign));
    CHECK(!partOf(Missing));
    CHECK(!partOf(11));
    CHECK(!partOf(0));
}

TEST(findsAllPartsForASlot) {
    startWithCar();
    const FakeParts game;
    VehiclePart room[8];
    CHECK(idsOf(partsIn(PartSlot::Engine, room)) == std::vector<uint32_t>({Stock, Sport, Race}));
    CHECK(idsOf(partsIn(PartSlot::Spoiler, room)) == std::vector<uint32_t>({Wing, Foreign}));
    CHECK_EQUAL(partsIn(PartSlot::Horn, room).size(), 0);
    const PartSlot both[] = {PartSlot::Engine, PartSlot::Spoiler};
    CHECK(idsOf(partsIn(both, room)) == std::vector<uint32_t>({Stock, Sport, Race, Wing, Foreign}));
    CHECK_EQUAL(partsIn(PartSlot::Engine, {room, 2}).size(), 2);
}

TEST(findsThePartsThatFitAVehicle) {
    const Vehicle car = startWithCar();
    const FakeParts game;
    VehiclePart room[mostFittingParts];
    CHECK(idsOf(car.fittingParts(room)) == std::vector<uint32_t>({Stock, Sport, Race, Wing}));

    wear({&game.assets[5]}); /* something from another model */
    CHECK(idsOf(car.fittingParts(room)) == std::vector<uint32_t>({Stock, Sport, Race, Wing, Foreign}));
    CHECK_EQUAL(car.fittingParts({room, 3}).size(), 3);
}

TEST(findsThePartsOfALook) {
    startWithCar();
    const FakeParts game;
    VehiclePart room[8];
    CHECK(idsOf(partsOf({.variant = 101, .detail = VehicleVariant::whole}, room)) ==
          std::vector<uint32_t>({Sport, Race}));
    CHECK_EQUAL(partsOf({.variant = 99, .detail = VehicleVariant::whole}, room).size(), 0);
    CHECK_EQUAL(partsOf({.variant = 101, .detail = 0}, room).size(), 0);
}

TEST(putsAPartInPlaceOfTheOldOne) {
    const Vehicle car = startWithCar();
    const FakeParts game;
    wear({&game.assets[3], &game.assets[0]});
    CHECK_EQUAL(car.partIn(PartSlot::Engine).id, Stock);
    CHECK(!car.partIn(PartSlot::Horn));

    car.fit(partOf(Race));
    CHECK_EQUAL(Remove::count, 1);
    CHECK_EQUAL(Remove::args[2].u, Stock);
    CHECK_EQUAL(Add::args[0].u, car.handle().lo);
    CHECK_EQUAL(Add::args[2].u, Race);

    car.fit(partOf(Wing)); /* it wears that one already */
    car.fit({});
    CHECK_EQUAL(Add::count, 1);
}

TEST(takesAPartOff) {
    const Vehicle car = startWithCar();
    const FakeParts game;
    wear({&game.assets[3]});
    car.takeOff(PartSlot::Engine);
    CHECK_EQUAL(Remove::count, 0);
    car.takeOff(PartSlot::Spoiler);
    CHECK_EQUAL(Remove::args[2].u, Wing);
}

TEST(wearsExactlyTheGivenParts) {
    const Vehicle car = startWithCar();
    const FakeParts game;
    VehiclePart room[8];
    wear({&game.assets[0], &game.assets[3]});
    CHECK(idsOf(car.parts(room)) == std::vector<uint32_t>({Stock, Wing}));

    const VehiclePart wanted[] = {partOf(Stock), partOf(Foreign)};
    car.wear(wanted);
    CHECK_EQUAL(Remove::count, 1);
    CHECK_EQUAL(Remove::args[2].u, Wing);
    CHECK_EQUAL(Add::count, 1);
    CHECK_EQUAL(Add::args[2].u, Foreign);
}

TEST(aVehicleThatIsGoneHasNoParts) {
    startWithCar();
    const FakeParts game;
    const Vehicle gone;
    VehiclePart room[8];
    CHECK(!gone.partIn(PartSlot::Engine));
    CHECK_EQUAL(gone.fittingParts(room).size(), 0);
}
