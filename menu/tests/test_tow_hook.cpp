#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "settings/settings.hpp"

#include "vehicle/tow_gear.hpp"

#include "ol/ol.hpp"

#include <cstring>

/* What hangs on the player's vehicle. */

using namespace ol;

namespace {

using Vehicles = test::FakeEntities<2>;
using PedVehicle = test::Recorded<natives::pedVehicle>;

constexpr int32_t truck = 0;
constexpr int32_t load = 1;

constexpr size_t idField = 0x9c;
constexpr size_t flagsField = 0x121;
constexpr size_t hitchField = 0x88;
constexpr size_t hookField = 0xd8;
constexpr uint8_t hasBoth = 5;

/* In the hitch and the hook. */
constexpr size_t trailerField = 0x108;
constexpr size_t staysField = 0x110;
constexpr size_t impactField = 0x122;
constexpr size_t explosionField = 0x123;
constexpr size_t swingField = 0xb8;
constexpr size_t ropeCountField = 0x1c4;
constexpr size_t ropesField = 0x1c8;
constexpr size_t loadField = 0xd8;
constexpr size_t ropeSize = 0x280;

alignas(8) uint8_t gear[0x130];
alignas(8) uint8_t hitch[0x200];
alignas(8) uint8_t hook[0x200];
alignas(8) uint8_t ropes[2 * ropeSize];

template <typename T> void set(uint8_t *data, size_t place, const T &value) {
    std::memcpy(data + place, &value, sizeof value);
}

template <typename T> T get(const uint8_t *data, size_t place) {
    T value;
    std::memcpy(&value, data + place, sizeof value);
    return value;
}

void start(const char *settings) {
    test::start(settings);
    std::memset(gear, 0, sizeof gear);
    std::memset(hitch, 0, sizeof hitch);
    std::memset(hook, 0, sizeof hook);
    std::memset(ropes, 0, sizeof ropes);
    Vehicles::use(EntityKind::Vehicle);
    PedVehicle::use();
    test::put(values::entityId, idField);
    test::put(
        menu::addresses::vehicleTowing,
        +[](uint32_t number) { return number == truck + 1 ? reinterpret_cast<uintptr_t>(gear) : 0; });
    Vehicles::set(truck, idField, truck + 1);
    Vehicles::set(load, idField, load + 1);
    set(gear, flagsField, hasBoth);
    set(gear, hitchField, static_cast<const uint8_t *>(hitch));
    set(gear, hookField, static_cast<const uint8_t *>(hook));
    set<uint8_t>(hook, impactField, 1);
    set(hook, swingField, 0.5F);
}

void drive(int32_t vehicle) {
    PedVehicle::result = Vehicles::handle(vehicle).lo;
    test::frames(2);
}

void checkIsNormal() {
    CHECK_EQUAL(get<uint8_t>(hitch, staysField), 0);
    CHECK_EQUAL(get<uint8_t>(hook, impactField), 1);
    CHECK_EQUAL(get<uint8_t>(hook, explosionField), 0);
    CHECK_EQUAL(get<float>(hook, swingField), 0.5F);
}

} // namespace

TEST(leavesTheTowHookAlone) {
    start("");
    drive(truck);
    checkIsNormal();
}

TEST(holdsWhatIsTowedUntilThePlayerGetsOut) {
    start("tow_hook_holds=1\n");
    drive(truck);
    CHECK_EQUAL(get<uint8_t>(hitch, staysField), 1);
    CHECK_EQUAL(get<uint8_t>(hook, impactField), 0);
    CHECK_EQUAL(get<uint8_t>(hook, explosionField), 1);
    CHECK_EQUAL(get<float>(hook, swingField), 0.0F);

    drive(load);
    checkIsNormal();
}

TEST(givesTheTowHookBackWhenSwitchedOff) {
    start("tow_hook_holds=1\n");
    drive(truck);
    switchAllOff();
    test::frames(2);
    checkIsNormal();
}

TEST(keepsWhatTheGameChangedOnTheTowHook) {
    start("tow_hook_holds=1\n");
    set<uint8_t>(hook, explosionField, 1); /* as a mission does */
    drive(truck);
    drive(load);
    CHECK_EQUAL(get<uint8_t>(hook, explosionField), 1);
}

TEST(knowsWhatIsTowed) {
    start("");
    const uintptr_t object = Vehicles::object(load);
    const auto pulls = [object] { return TowGear::of(Vehicles::entity(truck)).pulls(object); };
    CHECK(!pulls());
    set(hitch, trailerField, object);
    CHECK(pulls());
    set(hitch, trailerField, uintptr_t{0});
    set(hook, ropeCountField, 2U);
    set(hook, ropesField, static_cast<const uint8_t *>(ropes));
    set(ropes, ropeSize + loadField, object);
    CHECK(pulls());
    set<uint8_t>(gear, flagsField, 0);
    CHECK(!pulls());
    CHECK(!TowGear::of(Vehicles::entity(load)).pulls(Vehicles::object(truck)));
}
