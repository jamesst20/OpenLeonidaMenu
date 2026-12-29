#include "vehicle/engine_sound.hpp"
#include "vehicle/engine_sound_abi.hpp"

#include "common/entity_data.hpp"
#include "common/game_lists.hpp"

using namespace ol;

namespace {

using menu::abi::DataKind;
using menu::abi::SoundSlot;
using menu::abi::SoundSource;

/* One of the sounds that a model has. */
struct ModelSound {
    SoundSlot slot;
    uint32_t link;
};

/* One of the sounds that a vehicle in the world has. */
struct VehicleSound {
    uintptr_t voice; /* or 0 while it is silent */
    uintptr_t unknown;
    uintptr_t sound;
};

/* What the game knows about its models. */
class ModelStore {
  public:
    ModelStore() : store_(memory::readPointer(menu::addresses::modelData.get())) {}

    /* Empty for a model without an engine. */
    [[nodiscard]] SoundSource engineOf(VehicleModel model) const {
        constexpr uint32_t mostSounds = 256;
        constexpr uintptr_t countAt = 4;
        constexpr uintptr_t soundsAt = 8;
        auto *const find = menu::addresses::modelDataFind.function<uintptr_t(uintptr_t, VehicleModel, DataKind)>();
        const uintptr_t data = store_ && find ? find(store_, model, DataKind::Vehicle) : 0;
        const uintptr_t list = data ? follow(data + menu::values::modelSounds.get(), DataKind::SoundList) : 0;
        const uint32_t count = list ? memory::read<uint32_t>(list + countAt) : 0;
        for (uint32_t i = 0; i < count && i < mostSounds; i++) {
            const uintptr_t place = list + soundsAt + (i * sizeof(ModelSound));
            if (memory::read<ModelSound>(place).slot == SoundSlot::Engine) {
                return {.sound = follow(place + offsetof(ModelSound, link), DataKind::EngineSound), .store = store_};
            }
        }
        return {};
    }

  private:
    [[nodiscard]] uintptr_t follow(uintptr_t link, DataKind kind) const {
        auto *const latest = menu::addresses::modelDataLatest.function<uint32_t(uint32_t)>();
        auto *const at = menu::addresses::modelDataAt.function<uintptr_t(uintptr_t, uint32_t, DataKind)>();
        return latest && at ? at(store_, latest(memory::read<uint32_t>(link)), kind) : 0;
    }

    uintptr_t store_;
};

/* What a vehicle plays, or 0. */
uintptr_t soundsOf(const Vehicle &vehicle) {
    const uintptr_t data = dataOf(vehicle, menu::addresses::vehicleData);
    const uintptr_t audio = data ? memory::readPointer(data + menu::values::vehicleAudio.get()) : 0;
    const bool isIts = audio && memory::readPointer(audio + menu::values::audioOwner.get()) == vehicle.object();
    return isIts ? audio + menu::values::audioSounds.get() : 0;
}

/* The game replaces the sound of the same kind, so there must be one, and it must not be about to start or stop. */
bool isReplaceable(uintptr_t sounds) {
    constexpr uintptr_t stateAt = 0x78;
    constexpr uint32_t isPlaying = 1;
    auto *const find = menu::addresses::vehicleSoundFind.function<uintptr_t(uintptr_t, SoundSlot)>();
    const uintptr_t place = find ? find(sounds, SoundSlot::Engine) : 0;
    const auto now = memory::read<VehicleSound>(place);
    if (place == 0 || now.sound == 0 || memory::read<DataKind>(now.sound) != DataKind::EngineSound) {
        return false;
    }
    return now.voice == 0 || memory::read<uint32_t>(now.voice + stateAt) == isPlaying;
}

/* The last vehicle that got the sound of another one. */
struct Borrowed {
    Vehicle vehicle;
    VehicleModel model = VehicleModel::None;
};
Borrowed borrowed;

/* Tells the player when it worked. */
void useEngineOf(const Vehicle &vehicle, VehicleModel model, const char *success) {
    auto *const set =
        menu::addresses::vehicleSoundSet.function<void(uintptr_t, SoundSource *, bool, uint32_t, void *)>();
    if (!vehicle) {
        showProblem("Get in a vehicle first.");
        return;
    }
    SoundSource engine = ModelStore().engineOf(model);
    const uintptr_t sounds = soundsOf(vehicle);
    if (engine.sound == 0) {
        showProblem("That vehicle has no engine sound.");
    } else if (sounds == 0 || !set || !isReplaceable(sounds)) {
        showProblem("The sound of this vehicle cannot be changed now.");
    } else {
        set(sounds, &engine, false, 0, nullptr);
        borrowed = {.vehicle = vehicle, .model = model};
        showHelp(success);
    }
}

constexpr auto soundNeeds =
    listOf<menu::addresses::vehicleData, menu::addresses::modelData, menu::addresses::modelDataFind,
           menu::addresses::modelDataLatest, menu::addresses::modelDataAt, menu::addresses::vehicleSoundFind,
           menu::addresses::vehicleSoundSet, menu::values::vehicleAudio, menu::values::audioOwner,
           menu::values::audioSounds, menu::values::modelSounds>;

void useOwn() {
    const Vehicle vehicle = Player::current().vehicle();
    useEngineOf(vehicle, static_cast<VehicleModel>(vehicle.model()), "Your vehicle has its own sound again.");
}

void useEngineOf(const CatalogEntry &entry) {
    char text[128];
    TextWriter(text).append("Your vehicle now sounds like: ", entry.name);
    useEngineOf(Player::current().vehicle(), vehicleOf(entry), text);
}

constexpr Item ownItem =
    Action("Its own sound", useOwn).needs(needs<soundNeeds>).about("Gives back the sound that belongs to your vehicle");

void openGroups(const Page & /*page*/) {
    static Catalog vehicles;
    vehicles = {
        .groups = vehicleGroups(),
        .choose = useEngineOf,
        .needs = needs<soundNeeds>,
        .above = &ownItem,
    };
    vehicles.open(engineSoundPage);
}

} // namespace

Page engineSoundPage = {.title = "Engine sound", .opened = openGroups, .keepsRows = true};

void writeEngineSound(TextWriter &out) {
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        out.append("Not in a vehicle");
        return;
    }
    const bool isBorrowed = vehicle == borrowed.vehicle && borrowed.model != static_cast<VehicleModel>(vehicle.model());
    const VehicleInfo *const info = isBorrowed ? infoOf(borrowed.model) : nullptr;
    out.append(info ? nameOf(*info) : "Its own");
}
