#include "check.hpp"
#include "fake_entities.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <vector>

using namespace ol;

namespace {

using Cars = test::FakeEntities<1>;

constexpr uint32_t carId = 0x840033;
constexpr size_t effectSize = 0x10a0;
constexpr size_t colorField = 0x300;

struct Owned {
    uint32_t owner;
    uint32_t unknown;
    uint64_t wheel;
    uint64_t kind;
    uint32_t number;
    uint32_t unknown2;
};

struct FakeEffects {
    static constexpr int32_t size = 4;

    struct Effects {
        const uint16_t *uses;
        uint64_t unknown[2];
        const uint8_t *items;
    };

    struct ByOwner {
        const Owned *items;
        uint32_t count;
        uint32_t stride;
    };

    static inline std::vector<uint8_t> items;
    static inline uint16_t uses[512];
    static inline Owned owned[size];
    static inline Effects effects;
    static inline ByOwner byOwner;

    static void answerCar(NativeContext *context) {
        const Handle car = Cars::handle(0);
        std::memcpy(context->result, &car, sizeof car);
    }

    static void use() {
        constexpr float white[4] = {1.0F, 1.0F, 1.0F, 1.0F};
        items.assign(size * effectSize, 0);
        for (int32_t i = 0; i < size; i++) {
            uses[i] = 5;
            std::memcpy(items.data() + (i * effectSize) + colorField, white, sizeof white);
        }
        /* smoke of the car, smoke that is over, something else of the car, and smoke of another one */
        owned[0] = {.owner = carId, .unknown = 0, .wheel = 1, .kind = 0, .number = 0x50000, .unknown2 = 0};
        owned[1] = {.owner = carId, .unknown = 0, .wheel = 1, .kind = 1, .number = 0x40001, .unknown2 = 0};
        owned[2] = {.owner = carId, .unknown = 0, .wheel = 0, .kind = 0, .number = 0x50002, .unknown2 = 0};
        owned[3] = {.owner = carId + 1, .unknown = 0, .wheel = 1, .kind = 0, .number = 0x50003, .unknown2 = 0};
        effects = {.uses = uses, .unknown = {}, .items = items.data()};
        byOwner = {.items = owned, .count = size, .stride = sizeof(Owned)};
        Cars::use(EntityKind::Vehicle);
        Cars::set(0, 0x9c, carId);
        test::put(values::entityId, 0x9c);
        test::put(natives::lastVehicle, answerCar);
        test::put(menu::addresses::effects, &effects);
        test::put(menu::addresses::effectsByOwner, &byOwner);
        test::put(menu::values::effectColor, colorField);
    }

    static float green(int32_t effect) {
        float value = 0.0F;
        std::memcpy(&value, items.data() + (effect * effectSize) + colorField + sizeof value, sizeof value);
        return value;
    }
};

} // namespace

TEST(colorsTheSmokeOfMyTyresOnly) {
    test::start("tyre_smoke=1");
    FakeEffects::use();
    test::openMenu();
    CHECK(FakeEffects::green(0) < 0.5F);
    for (const int32_t other : {1, 2, 3}) {
        CHECK_EQUAL(FakeEffects::green(other), 1.0F);
    }
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::select("Tyre smoke colour"));
    CHECK_EQUAL(test::selectedSample(), 0xff0c0cU);
    test::press(buttons::padLeft);
    test::frame();
    CHECK_EQUAL(FakeEffects::green(0), 1.0F);
    CHECK_EQUAL(test::selectedSample(), noColor); /* Natural */
    test::press(buttons::padLeft);
    CHECK_EQUAL(test::selectedSample(), 0x00e5ffU); /* Own colour */
    test::frame();
    CHECK(FakeEffects::green(0) > 0.8F && FakeEffects::green(0) < 1.0F);
    test::press(buttons::padLeft);
    CHECK_EQUAL(test::selectedSample(), noColor); /* Rainbow */
}
