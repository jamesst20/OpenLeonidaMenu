#include "check.hpp"
#include "core/spawn_abi.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <array>
#include <cstring>

/* Items that lie on the ground until the player walks to them. */

using namespace ol;

namespace {

using Objects = test::FakeEntities<2>;
using ModelLoaded = test::Recorded<natives::modelLoaded>;
using RayStart = test::Recorded<natives::rayStart>;
using Health = test::Recorded<natives::entityHealth>;

constexpr uint32_t apple = 0xf7680b7a;
constexpr uint64_t appleModel = 0x1122334455667788;
constexpr uint32_t muesli = 0x36e74621; /* without a model */

constexpr size_t archetypeField = 0x20;
constexpr size_t modelField = 0x60;
constexpr size_t placeField = 0x70;
constexpr size_t numberField = 0x9c;

struct CatalogItem {
    uint32_t id;
    uint8_t unknown1[0x24];
    uint64_t model;
    uint8_t unknown2[0x38];
};

const CatalogItem items[] = {{.id = muesli, .model = 0}, {.id = apple, .model = appleModel}};
alignas(8) uint8_t catalog[0x68];
const void *const catalogPointer = catalog;

alignas(8) uint8_t archetype[modelField + 8];
alignas(8) uint8_t inventory[0x400];
const void *const component[4] = {nullptr, nullptr, nullptr, inventory};

Vec3 objectPlace;
int32_t made;
int32_t removals;
int32_t given;
bool isFull;

int32_t createObject(uintptr_t /*queue*/, const detail::PropOptions *request, const void *, const void *, void *,
                     detail::PropUnusedOptions) {
    const auto *options = reinterpret_cast<const uint8_t *>(request);
    std::memcpy(archetype + modelField, options + modelField, sizeof(uint64_t));
    Objects::set(1, archetypeField, static_cast<const uint8_t *>(archetype));
    Objects::set(1, numberField, 9U);
    std::array<float, 3> place = {};
    std::memcpy(&place, options + 0x40, sizeof place);
    Objects::set(1, placeField, place);
    made++;
    return 0;
}

uintptr_t findObject(const Handle *entity) {
    if (entity->lo != Objects::handle(1).lo) {
        return fake::entityObject(entity);
    }
    return removals == 0 ? Objects::object(1) : 0;
}

void answerPosition(NativeContext *context) {
    const bool isObject = context->args[0].u == Objects::handle(1).lo;
    std::memcpy(context->result, isObject ? &objectPlace : &fake::playerPosition, sizeof objectPlace);
}

void openConsumables() {
    static const uint32_t objectQueue[8] = {0, 0, 0, 0, 0, 0, 0, 4};
    static const void *queuePointer = objectQueue;
    static const uint32_t refused = 7;
    static const void *const itemPointer = items;
    constexpr uint16_t itemCount = 2;
    test::start();
    made = removals = given = 0;
    isFull = false;
    std::memcpy(catalog + 0x58, &itemPointer, sizeof itemPointer);
    std::memcpy(catalog + 0x60, &itemCount, sizeof itemCount);
    objectPlace = fake::playerPosition + Vec3{.y = 2.5F};
    Health::use();
    Health::result = 100;
    RayStart::use();
    RayStart::result = 1;
    ModelLoaded::use();
    ModelLoaded::result = 1;
    Objects::use(EntityKind::Object);
    test::put(natives::rayResult, +[](NativeContext *context) { context->result[0].i = 2; });
    test::put(addresses::itemCatalog, &catalogPointer);
    test::put(addresses::inventoryOf, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&component); });
    test::put(addresses::noRequest, &refused);
    test::put(
        addresses::inventoryGive, +[](uint32_t *request, InventoryData * /*to*/, ItemId item, int64_t amount,
                                      uint32_t /*reason*/, const void * /*options*/) {
            CHECK_EQUAL(static_cast<uint32_t>(item), apple);
            *request = isFull ? refused : 1;
            given += isFull ? 0 : static_cast<int32_t>(amount);
        });
    test::put(addresses::entityObject, findObject);
    test::put(addresses::entityDelete, +[](uintptr_t /*object*/) { removals++; });
    test::put(addresses::objectCreate, createObject);
    test::put(addresses::objectNumber, +[](uint32_t *number) { *number = 1; });
    test::put(addresses::objectQueue, &queuePointer);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::entityId, numberField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, 0x7c);
    test::put(values::archetypeModel, modelField);
    test::put(natives::entityPosition, answerPosition);
    test::putRest(needs<propNeeds, Entity::removeNeeds, natives::entityKeep, Entity::moveNeeds, Inventory::itemNeeds>);
    test::openMenu();
    CHECK(rows::choose("Player"));
    CHECK(rows::choose("Food, drinks and medicine"));
    CHECK(rows::select("Put it"));
    test::press(buttons::padRight);
    CHECK(rows::select("Amount"));
    test::press(buttons::padRight);
    CHECK(rows::choose("Food (22)"));
}

} // namespace

TEST(anItemOnTheGroundIsPickedUp) {
    openConsumables();
    CHECK(rows::choose("Apple"));
    test::frames(20);
    CHECK_EQUAL(made, 1);
    CHECK_EQUAL(given, 0);

    objectPlace = fake::playerPosition + Vec3{.y = 0.5F, .z = -0.9F};
    isFull = true;
    test::frames(20);
    CHECK_EQUAL(given, 0);
    CHECK_EQUAL(removals, 0);
    isFull = false;
    test::frames(20);
    CHECK_EQUAL(given, 0); /* not before the player has walked away */
    objectPlace.y += 5.0F;
    test::frames(20);
    objectPlace.y -= 5.0F;
    test::frames(20);
    CHECK_EQUAL(given, 2);
    CHECK_EQUAL(removals, 1);
}

TEST(anItemWithoutAModelCannotLieOnTheGround) {
    openConsumables();
    CHECK(rows::choose("Muesli"));
    test::frames(20);
    CHECK_EQUAL(made, 0);
    CHECK(test::game.message.find("no object") != std::string::npos);
}
