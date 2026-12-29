#include "groups.hpp"
#include "rows.hpp"
#include "vehicle/engine_sound_abi.hpp"

#include "check.hpp"
#include "fake_car.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

constexpr uint32_t engineSlot = 0x1324c9da;
constexpr uint32_t engineSound = 139;

/* Links in the store are the number of the thing they lead to. */
enum Link : uint32_t { OwnList, OtherList, OwnEngine, OtherEngine };

struct Sounds {
    uint32_t unknown = 168;
    uint32_t count = 2;
    uint32_t links[4];
};

struct Model {
    uint8_t unknown[0xc];
    uint32_t sounds;
};

struct Playing {
    uintptr_t voice;
    uintptr_t unknown;
    const uint32_t *sound;
};

const Sounds ownSounds = {.links = {1, OtherEngine, engineSlot, OwnEngine}};
const Sounds otherSounds = {.links = {1, OwnEngine, engineSlot, OtherEngine}};
const Model own = {.unknown = {}, .sounds = OwnList};
const Model other = {.unknown = {}, .sounds = OtherList};
const uint32_t engines[] = {engineSound, engineSound};
const uint32_t store = 0;
const uint32_t *const storePointer = &store;

alignas(8) uint8_t audio[0x20];
uint8_t *audioPointer = audio;
Playing playing;
uint32_t voice[0x20];
uint64_t otherModel;
int32_t changes;

uintptr_t findModel(uintptr_t /*store*/, VehicleModel model, menu::abi::DataKind kind) {
    CHECK_EQUAL(static_cast<uint32_t>(kind), 9U);
    const uint64_t modelId = static_cast<uint64_t>(model);
    return reinterpret_cast<uintptr_t>(modelId == FakeCar::model ? &own : modelId == otherModel ? &other : nullptr);
}

uintptr_t at(uintptr_t from, uint32_t place, menu::abi::DataKind kind) {
    CHECK(from == reinterpret_cast<uintptr_t>(&store));
    CHECK_EQUAL(static_cast<uint32_t>(kind), place < OwnEngine ? 168U : engineSound);
    const void *const things[] = {&ownSounds, &otherSounds, &engines[0], &engines[1]};
    return reinterpret_cast<uintptr_t>(things[place]);
}

void setSound(uintptr_t sounds, menu::abi::SoundSource *source, bool keep, uint32_t slot, void *nothing) {
    CHECK(sounds == reinterpret_cast<uintptr_t>(audio + 0x10));
    CHECK(!keep && slot == 0 && nothing == nullptr);
    CHECK(source->store == reinterpret_cast<uintptr_t>(&store));
    playing.sound = reinterpret_cast<const uint32_t *>(source->sound);
    changes++;
}

void openSounds() {
    test::start();
    FakeCar::use({}, {});
    changes = 0;
    voice[0x1e] = 1;
    playing = {.voice = reinterpret_cast<uintptr_t>(voice), .unknown = 0, .sound = &engines[0]};
    otherModel = groupOf(VehicleKind::Super).entries[0].id;
    const uintptr_t owner = Player::current().vehicle().object();
    std::memcpy(audio, &owner, sizeof owner);
    test::put(
        menu::addresses::vehicleData, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&audioPointer); });
    test::put(menu::addresses::modelData, &storePointer);
    test::put(menu::addresses::modelDataFind, findModel);
    test::put(menu::addresses::modelDataLatest, +[](uint32_t link) { return link; });
    test::put(menu::addresses::modelDataAt, at);
    test::put(
        menu::addresses::vehicleSoundFind, +[](uintptr_t /*sounds*/, menu::abi::SoundSlot slot) {
            return reinterpret_cast<uintptr_t>(static_cast<uint32_t>(slot) == engineSlot ? &playing : nullptr);
        });
    test::put(menu::addresses::vehicleSoundSet, setSound);
    test::put(menu::values::vehicleAudio, 0);
    test::put(menu::values::audioOwner, 0);
    test::put(menu::values::audioSounds, 0x10);
    test::put(menu::values::modelSounds, offsetof(Model, sounds));
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Engine sound"));
}

void chooseFrom(VehicleKind kind, int32_t entry) {
    const CatalogGroup &group = groupOf(kind);
    CHECK(rows::choose(labelOf(group).c_str()));
    CHECK(rows::choose(group.entries[entry].name));
}

} // namespace

TEST(givesTheEngineOfAnotherVehicleAndTheOwnOneBack) {
    openSounds();
    CHECK(rows::choose("Its own sound"));
    CHECK(playing.sound == &engines[0]);
    CHECK_EQUAL(changes, 1);
    CHECK(test::game.message.find("its own sound again") != std::string::npos);
    chooseFrom(VehicleKind::Super, 0);
    CHECK(playing.sound == &engines[1]);
    CHECK_EQUAL(changes, 2);
    CHECK(test::game.message.find(groupOf(VehicleKind::Super).entries[0].name) != std::string::npos);
}

TEST(showsWhoseEngineItIsOnTheRow) {
    openSounds();
    const std::string borrowed = std::string(">") + groupOf(VehicleKind::Super).entries[0].name + "<";
    CHECK(rows::choose("Its own sound"));
    test::press(buttons::circle);
    test::frame();
    CHECK(test::shows(">Its own<"));
    CHECK(rows::choose("Engine sound"));
    chooseFrom(VehicleKind::Super, 0);
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::frame();
    CHECK(test::shows(borrowed.c_str()));
    CHECK(!test::shows(">Its own<"));
}

TEST(leavesTheEngineSoundWhenItCannotChange) {
    openSounds();
    voice[0x1e] = 2; /* about to stop */
    CHECK(rows::choose("Its own sound"));
    voice[0x1e] = 1;
    playing.sound = nullptr;
    CHECK(rows::choose("Its own sound"));
    playing.sound = &engines[0];
    chooseFrom(VehicleKind::Super, 1); /* it has none */
    CHECK_EQUAL(changes, 0);
    CHECK(test::game.message.find("sounds like") == std::string::npos);
}
