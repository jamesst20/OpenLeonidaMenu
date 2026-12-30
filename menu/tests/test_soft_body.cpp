#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "settings/settings.hpp"

#include "ol/ol.hpp"

#include <cstring>

/* Vehicles that crumple more in a crash. */

using namespace ol;

namespace {

using Vehicles = test::FakeEntities<2>;
using PedVehicle = test::Recorded<natives::pedVehicle>;

constexpr size_t kindField = 0x30;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;
constexpr size_t idField = 0x9c;
constexpr size_t firmnessField = 0x274;

constexpr int32_t own = 0;
constexpr int32_t other = 1;

alignas(8) uint8_t bodies[2][0x280];

float firmness(int32_t vehicle) {
    float value = 0.0F;
    std::memcpy(&value, bodies[vehicle] + firmnessField, sizeof value);
    return value;
}

void setFirmness(int32_t vehicle, float value) {
    std::memcpy(bodies[vehicle] + firmnessField, &value, sizeof value);
}

void start(const char *settings) {
    test::start(settings);
    Vehicles::use(EntityKind::Vehicle);
    PedVehicle::use();
    test::put(values::entityKind, kindField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(values::entityId, idField);
    test::put(
        natives::entityPosition, +[](NativeContext *context) {
            std::memcpy(context->result, &fake::playerPosition, sizeof fake::playerPosition);
        });
    test::put(
        menu::addresses::vehicleBody, +[](uint32_t number) { return reinterpret_cast<uintptr_t>(bodies[number]); });
    test::put(
        menu::natives::vehicleCrumple, +[](NativeContext *context) {
            setFirmness(static_cast<int32_t>(context->args[0].u - Vehicles::firstHandle), context->args[2].f);
        });
    for (int32_t i = 0; i < 2; i++) {
        Vehicles::set(i, kindField, EntityKind::Vehicle);
        Vehicles::set(i, placeField, fake::playerPosition);
        Vehicles::set(i, idField, i);
        setFirmness(i, 1.0F);
    }
    PedVehicle::result = Vehicles::handle(own).lo;
    test::frames(20);
}

} // namespace

TEST(softensOnlyThePlayersVehicle) {
    start("extreme_crash_damage=2\n");
    CHECK_EQUAL(firmness(own), 0.25F);
    CHECK_EQUAL(firmness(other), 1.0F);

    PedVehicle::result = Vehicles::handle(other).lo;
    test::frames(20);
    CHECK_EQUAL(firmness(own), 1.0F);
    CHECK_EQUAL(firmness(other), 0.25F);

    switchAllOff();
    test::frames(2);
    CHECK_EQUAL(firmness(other), 1.0F);
}

TEST(softensTheVehiclesAroundToo) {
    start("extreme_crash_damage=1\nextreme_crash_damage_others=1\n");
    CHECK_EQUAL(firmness(own), 0.5F);
    CHECK_EQUAL(firmness(other), 0.5F);
    switchAllOff();
    test::frames(2);
    CHECK_EQUAL(firmness(own), 1.0F);
    CHECK_EQUAL(firmness(other), 1.0F);
}

TEST(neverSoftensMoreThanTheGameAllows) {
    start("");
    setFirmness(own, 0.5F);
    test::openMenu();
    CHECK(rows::select("Extreme crash damage"));
    test::press(buttons::padLeft); /* the last one */
    test::frames(20);
    CHECK_EQUAL(firmness(own), 0.1F);
    test::press(buttons::padRight);
    test::frames(2);
    CHECK_EQUAL(firmness(own), 0.5F);
}

TEST(noVisualDamageWinsOverExtremeDamage) {
    start("extreme_crash_damage=2\nno_visual_damage=1\n");
    CHECK_EQUAL(firmness(own), 1.0F);
}
