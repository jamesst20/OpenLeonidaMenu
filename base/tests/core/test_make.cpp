#include "check.hpp"
#include "core/outfit_abi.hpp"
#include "core/spawn_abi.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <array>
#include <string_view>
#include <vector>

/* New people, objects and vehicles, explosions and effects. */

using namespace ol;

namespace {

using ModelRequest = test::Recorded<natives::modelRequest>;
using ModelLoaded = test::Recorded<natives::modelLoaded>;
using ModelRelease = test::Recorded<natives::modelRelease>;
using OutfitLoaded = test::Recorded<natives::outfitLoaded>;
using Entities = test::FakeEntities<2>;

constexpr uint64_t model = 0x1234567890;
constexpr uint32_t modelPlace = 0x77; /* in the game's table */
constexpr uint64_t outfit = 0xabc;

constexpr int32_t vehicleBusy = 1;
constexpr int32_t vehicleQueued = 5;

constexpr size_t archetypeField = 0x20;
constexpr size_t idField = 0x9c;

/* The game's hash table of models: one bucket, with the model at its place. */
struct ModelTable {
    uint32_t unknown1 = 0;
    uint32_t buckets = 1; /* the table starts here */
    uint32_t unknown2 = 0;
    uint32_t count = 1;
    const uint64_t *models = &model;
    uint64_t unknown3 = 0;
    const uint32_t *places = &modelPlace;
    uint8_t unknown4[0x38] = {};
};

/* What the menu made, and what it told the game. */
struct Made {
    int32_t answers = 0;
    Entity entity;
    uint32_t place = 0;
    std::array<float, 3> position = {};
    int32_t outfitsReleased = 0;
    int32_t requests = 0; /* for a vehicle */
    int32_t vehicleAnswer = vehicleQueued;
    VehicleResult vehicleResult = VehicleResult::Made;
    uint64_t model = 0;
    bool isWholeVariant = false;
    bool isVariant = false;
    std::vector<uint32_t> details;
};

ModelTable modelTable;
Made made;
alignas(8) uint8_t archetype[0x80];
uint32_t outside;
const uint32_t objectQueue[8] = {0, 0, 0, 0, 0, 0, 0, 4};
const void *queuePointer = objectQueue;

template <typename T> void ready(const T &entity) {
    made.entity = entity;
    made.answers++;
}

void putObject(int32_t slot, uint32_t id) {
    const void *const type = archetype;
    Entities::set(slot, archetypeField, type);
    Entities::set(slot, idField, id);
}

/* --- The game's functions --- */

detail::GameOutfit findOutfit(uint64_t wanted, uint32_t variant) {
    return {.id = wanted == model ? outfit : 0, .variant = variant};
}

void loadOutfit(const detail::GameOutfit *clothes, int32_t, void *, detail::OutfitLoadOptions) {
    CHECK_EQUAL(clothes->id, outfit);
}

void releaseOutfit(const detail::GameOutfit * /*clothes*/) {
    made.outfitsReleased++;
}

uintptr_t createPerson(const detail::PersonOptions *request) {
    const auto *options = reinterpret_cast<const uint8_t *>(request);
    std::memcpy(&made.place, options + 0xc, sizeof made.place);
    std::memcpy(&made.position, options + 0x40, sizeof made.position);
    return Entities::object(1);
}

void addPerson(uintptr_t object, uint32_t, bool, uintptr_t, int32_t, int32_t, bool, bool, bool) {
    CHECK_EQUAL(object, Entities::object(1));
}

int32_t createObject(uintptr_t queue, const detail::PropOptions *request, const void *, const void *, void *,
                     detail::PropUnusedOptions) {
    const auto *options = reinterpret_cast<const uint8_t *>(request);
    uint64_t wanted = 0;
    std::memcpy(&wanted, options + 0x60, sizeof wanted);
    CHECK(queue == reinterpret_cast<uintptr_t>(objectQueue));
    CHECK_EQUAL(wanted, model);
    putObject(1, 9);
    return 0;
}

int32_t createVehicle(const detail::VehicleOptions *request, const void * /*extras*/, detail::VehicleAnswer *answer) {
    const auto *options = reinterpret_cast<const uint8_t *>(request);
    std::memcpy(&made.model, options, sizeof made.model);
    std::memcpy(&made.position, options + 0x20, sizeof made.position);
    std::memcpy(&made.isWholeVariant, options + 0x46, sizeof made.isWholeVariant);
    std::memcpy(&made.isVariant, options + 0x47, sizeof made.isVariant);
    int32_t detailCount = 0;
    const uint32_t *details = nullptr;
    std::memcpy(&detailCount, options + 0x5c, sizeof detailCount);
    std::memcpy(&details, options + 0x60, sizeof details);
    made.details.assign(details, details + detailCount);
    made.requests++;
    *answer = static_cast<detail::VehicleAnswer>(made.vehicleAnswer);
    return made.vehicleAnswer == vehicleQueued ? 9 : -1;
}

void nextNumber(uint32_t *number) {
    *number = 1;
}

void start() {
    test::start();
    made = {};
    ModelRequest::use();
    ModelLoaded::use();
    ModelRelease::use();
    OutfitLoaded::use();
    Entities::use(EntityKind::Object);
    test::put(addresses::outfitFind, findOutfit);
    test::put(addresses::outfitLoad, loadOutfit);
    test::put(addresses::outfitRelease, releaseOutfit);
    test::put(addresses::personCreate, createPerson);
    test::put(addresses::personAdd, addPerson);
    test::put(addresses::modelTable, &modelTable.buckets);
    test::put(addresses::outside, &outside);
    test::put(addresses::objectCreate, createObject);
    test::put(addresses::objectNumber, nextNumber);
    test::put(addresses::objectQueue, &queuePointer);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::entityPlace, 0x70);
    test::put(values::entityCell, 0x7c);
    test::put(values::entityId, idField);
    test::put(values::archetypeModel, 0x60);
    std::memcpy(archetype + 0x60, &model, sizeof model);
}

} // namespace

TEST(makesAPersonOnceEverythingIsLoaded) {
    const PersonRequest request = {.model = model, .position = {1.0F, 2.0F, 3.0F}, .forward = {0.0F, 1.0F, 0.0F}};
    start();
    CHECK(requestPerson(request, ready));
    CHECK(!requestPerson(request, ready)); /* one at a time */
    CHECK_EQUAL(ModelRequest::count, 1);
    test::frame();
    ModelLoaded::result = 1;
    test::frames(2);
    CHECK_EQUAL(made.answers, 0);
    OutfitLoaded::result = 1;
    test::frame();
    CHECK_EQUAL(made.answers, 1);
    CHECK(made.entity == Entities::entity(1));
    CHECK_EQUAL(made.place, modelPlace);
    CHECK_EQUAL(made.position[1], 2.0F);
    CHECK_EQUAL(made.outfitsReleased, 1);
    CHECK_EQUAL(ModelRelease::count, 1);
    test::frame();
    CHECK_EQUAL(made.answers, 1);
    CHECK_EQUAL(madeEntities().size(), 1);
    CHECK(madeEntities()[0] == Entities::entity(1));
}

TEST(forgetsWhatIsGone) {
    start();
    CHECK_EQUAL(madeEntities().size(), 0);
    CHECK(requestProp({.model = model, .position = {}, .forward = {0.0F, 2.0F, 0.0F}}, ready));
    ModelLoaded::result = 1;
    test::frames(2);
    CHECK_EQUAL(madeEntities().size(), 1);
    CHECK(madeEntities()[0] == Entities::entity(1));
    Entities::use(EntityKind::Object);
    test::put(addresses::entityObject, +[](const Handle * /*entity*/) { return uintptr_t{0}; });
    CHECK_EQUAL(madeEntities().size(), 0);
}

TEST(givesUpOnAPersonThatDoesNotLoad) {
    const PersonRequest request = {.model = model, .position = {}, .forward = {}};
    start();
    CHECK(requestPerson(request, ready));
    test::frames(310);
    CHECK_EQUAL(made.answers, 1);
    CHECK(!made.entity.handle());
    CHECK_EQUAL(madeEntities().size(), 0);
    CHECK_EQUAL(ModelRelease::count, 1);
    CHECK(requestPerson(request, ready));
}

TEST(makesAnObject) {
    const PropRequest request = {.model = model, .position = {}, .forward = {0.0F, 2.0F, 0.0F}};
    start();
    putObject(0, 5); /* one like it is already there */
    CHECK(requestProp(request, ready));
    ModelLoaded::result = 1;
    test::frame();
    CHECK_EQUAL(made.answers, 0);
    test::frame();
    CHECK_EQUAL(made.answers, 1);
    CHECK(made.entity == Entities::entity(1));
}

/* --- Vehicles --- */

namespace {

using Keep = test::Recorded<natives::entityKeep>;
using OnGround = test::Recorded<natives::vehicleOnGround>;

constexpr VehicleRequest someVehicle = {
    .model = static_cast<VehicleModel>(model), .position = {.x = 1.0F, .y = 2.0F, .z = 3.0F}, .forward = {.y = 1.0F}};

void vehicleReady(const Vehicle &vehicle, VehicleResult result) {
    ready(vehicle);
    made.vehicleResult = result;
}

/* One of the same model is already there. */
void startWithVehicle() {
    start();
    Keep::use();
    OnGround::use();
    Entities::use(EntityKind::Vehicle);
    test::put(addresses::vehicleCreate, createVehicle);
    putObject(0, 100);
    ModelLoaded::result = 1;
}

} // namespace

TEST(makesAVehicle) {
    startWithVehicle();
    CHECK(requestVehicle(someVehicle, vehicleReady));
    CHECK(!requestVehicle(someVehicle, vehicleReady)); /* one at a time */
    test::frames(5);
    CHECK_EQUAL(made.requests, 1);
    CHECK_EQUAL(made.model, model);
    CHECK_EQUAL(made.position[2], 3.0F);
    CHECK_EQUAL(made.answers, 0);

    putObject(1, 101);
    test::frames(3);
    CHECK_EQUAL(made.answers, 1);
    CHECK(made.entity == Entities::entity(1));
    CHECK_EQUAL(Keep::count, 1);
    CHECK_EQUAL(OnGround::count, 1);
    CHECK_EQUAL(ModelRelease::count, 1);
}

TEST(aVehicleCanStartInTheAir) {
    startWithVehicle();
    VehicleRequest request = someVehicle;
    request.inTheAir = true;
    CHECK(requestVehicle(request, vehicleReady));
    test::frames(5);
    putObject(1, 101);
    test::frame();
    CHECK_EQUAL(made.answers, 1);
    CHECK_EQUAL(OnGround::count, 0);
}

TEST(aVehicleCanHaveAReadyMadeLook) {
    constexpr uint32_t variant = 0x55;
    constexpr uint32_t detail = 0x66;
    VehicleRequest request = someVehicle;
    startWithVehicle();
    CHECK(requestVehicle(request, vehicleReady));
    test::frames(5);
    CHECK_EQUAL(made.model, model);
    CHECK(!made.isVariant && !made.isWholeVariant);

    startWithVehicle();
    request.look = {.variant = variant, .detail = detail};
    CHECK(requestVehicle(request, vehicleReady));
    test::frames(5);
    CHECK_EQUAL(ModelRequest::args[0].u, model); /* what is loaded stays the same */
    CHECK_EQUAL(made.model, variant);
    CHECK(made.isVariant && !made.isWholeVariant);
    CHECK(made.details == std::vector<uint32_t>({detail}));

    startWithVehicle();
    request.look = {.variant = variant, .detail = VehicleVariant::whole};
    CHECK(requestVehicle(request, vehicleReady));
    test::frames(5);
    CHECK(!made.isVariant && made.isWholeVariant);
    CHECK(made.details.empty());
}

TEST(asksAgainForAVehicleWhileTheGameIsBusy) {
    startWithVehicle();
    made.vehicleAnswer = vehicleBusy;
    CHECK(requestVehicle(someVehicle, vehicleReady));
    test::frames(5);
    CHECK(made.requests > 1);
    CHECK_EQUAL(made.answers, 0);

    made.vehicleAnswer = 0; /* refused */
    test::frame();
    CHECK_EQUAL(made.answers, 1);
    CHECK(!made.entity.handle());
    CHECK(made.vehicleResult == VehicleResult::Refused);
    CHECK_EQUAL(ModelRelease::count, 1);
}

TEST(givesUpOnAVehicleThatDoesNotLoad) {
    startWithVehicle();
    ModelLoaded::result = 0;
    CHECK(requestVehicle(someVehicle, vehicleReady));
    test::frames(310);
    CHECK_EQUAL(made.answers, 1);
    CHECK_EQUAL(made.requests, 0);
    CHECK(made.vehicleResult == VehicleResult::NotLoaded);
}

TEST(explodes) {
    using Explosion = test::Recorded<natives::explosion>;
    using PedExplosion = test::Recorded<natives::pedExplosion>;
    const Vec3 position = {1.0F, 2.0F, 3.0F};
    start();
    Explosion::use();
    PedExplosion::use();
    explodeByNobodyAt(position, ExplosionKind::Rocket, 2.0F);
    CHECK_EQUAL(Explosion::args[2].u, 38);
    CHECK_EQUAL(Explosion::args[6].u, 0); /* seen */
    knockOverAt(position);
    CHECK_EQUAL(Explosion::args[6].u, 1);
    CHECK_EQUAL(PedExplosion::count, 0);
    explodeAt(position, ExplosionKind::Grenade, 1.0F);
    CHECK_EQUAL(PedExplosion::count, 1);
}

TEST(knowsTheKindOfEveryNamedExplosion) {
    const Names names = explosionNames;
    for (int32_t i = 1; i < names.size(); i++) {
        if (std::string_view(names[i]) == "Rocket") {
            CHECK_EQUAL(chosenExplosion(i), ExplosionKind::Rocket);
        }
        if (std::string_view(names[i]) == "Firework") {
            CHECK_EQUAL(chosenExplosion(i), ExplosionKind::Firework);
        }
    }
    CHECK_EQUAL(static_cast<int32_t>(chosenExplosion(names.size() - 1)), 62);
}

TEST(anEffectGoesOnUntilItIsNotWanted) {
    using Loaded = test::Recorded<natives::particlesLoaded>;
    using Load = test::Recorded<natives::particlesLoad>;
    using Use = test::Recorded<natives::particlesUse>;
    using Loop = test::Recorded<natives::particleLoop>;
    using Stop = test::Recorded<natives::particleStop>;
    using Exists = test::Recorded<natives::particleExists>;
    const Particle smoke = {.effect = 11, .file = 22};
    const Entity entity = Entities::entity(0);
    ParticleLoop loop;
    start();
    Loaded::use();
    Load::use();
    Use::use();
    Loop::use();
    Stop::use();
    Exists::use();
    Loop::result = 5;
    Exists::result = 1;
    loop.update(&smoke, entity, 1.0F, 0);
    CHECK_EQUAL(Load::args[0].u, 22);
    CHECK_EQUAL(Loop::count, 0);
    Loaded::result = 1;
    loop.update(&smoke, entity, 1.0F, 0);
    loop.update(&smoke, entity, 1.0F, 0);
    CHECK_EQUAL(Loop::count, 1);
    CHECK_EQUAL(Loop::args[0].u, 11);
    loop.update(nullptr, entity, 1.0F, 0);
    CHECK_EQUAL(Stop::args[0].u, 5);
}
