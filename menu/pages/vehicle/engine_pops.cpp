#include "vehicle/engine_pops.hpp"

#include "common/entity_data.hpp"
#include "vehicle/engine_sound_abi.hpp"

using namespace ol;

namespace {

using menu::abi::DataKind;
using menu::abi::SoundSlot;

constexpr PopLimits freeLimits = {.gap = 0.02F, .revs = 0.0F};

/* Of the flags of an engine: whether it pops. Without it, the game only does it with another exhaust. */
constexpr uint32_t popAnswer = 0b1100;
constexpr uint32_t doesPop = 0b0100;

/* The dice give 0 to 1, so these are always below the chances, and always above the limit or always below it. */
constexpr PopDice bangDice = {.middle = -1.0F, .spread = 0.0F, .limit = -1.0F, .pause = 0};
constexpr PopDice crackleDice = {.middle = -1.0F, .spread = 0.0F, .limit = 2.0F, .pause = 0};

struct VehicleSound {
    uintptr_t voice;
    uintptr_t unknown;
    uintptr_t sound;
};

constexpr float withGas = 1.0F;
constexpr float moreThanGas = 1.1F; /* so that even full gas is less than before */

bool isBetween(float value, float least, float most) {
    return value >= least && value <= most;
}

/* One part of what the game knows about its sounds: a block of data, and a list of what is where in it. */
class SoundStore {
  public:
    explicit SoundStore(uintptr_t store) {
        constexpr uintptr_t partAt = 0x58;
        const uintptr_t part = store ? memory::readPointer(store + partAt) : 0;
        if (part != 0) {
            first_ = memory::readPointer(part + 0x10);
            size_ = memory::read<uint32_t>(part + 0x18);
            count_ = memory::read<uint32_t>(part + 0x90);
            places_ = memory::readPointer(part + 0x98);
        }
    }

    [[nodiscard]] uintptr_t first() const { return first_; }

    /* Where a link leads to, from the start of the sounds, or 0. The upper bits say which list it is in. */
    [[nodiscard]] uintptr_t placeOf(uint32_t link) const {
        constexpr uint32_t indexBits = 20;
        constexpr uintptr_t placeSize = 10;
        constexpr uintptr_t offsetAt = 4;
        constexpr uintptr_t blockAt = 8;
        const uint32_t index = link & ((1U << indexBits) - 1);
        const uintptr_t place = places_ + (index * placeSize);
        if (places_ == 0 || index >= count_ || memory::read<uint16_t>(place + blockAt) != sounds) {
            return 0;
        }
        return memory::read<uint32_t>(place + offsetAt);
    }

    /* 0 if it is not inside. */
    template <typename T> [[nodiscard]] T read(uintptr_t place) const {
        return has(place) ? memory::read<T>(first_ + place) : T{};
    }

    [[nodiscard]] bool has(uintptr_t place) const {
        return first_ != 0 && place != 0 && place + sizeof(uint64_t) <= size_;
    }

    static constexpr uint32_t sounds = 1; /* the block with the sounds themselves; the other one has the engines */

  private:
    uintptr_t first_ = 0;
    uint32_t size_ = 0;
    uint32_t count_ = 0;
    uintptr_t places_ = 0;
};

SoundStore engineStore() {
    return SoundStore(memory::readPointer(menu::addresses::modelData.get()));
}

SoundStore soundStore() {
    const uintptr_t engines = menu::addresses::modelData.get();
    return SoundStore(engines != 0 ? memory::readPointer(engines + sizeof(uintptr_t)) : 0);
}

/* What the pieces of a sound do. */
enum class Piece : uint8_t {
    None = 0,
    Play = 6,
    Set = 27,
    Either = 28,
    Work = 29,
    Roll = 30,
    Choose = 37,
    Delay = 48,
    Case = 54,
};

/* The pieces are in a row, each with a link to the next one. Names are numbers, made in the way of the game. */
class SoundPieces {
  public:
    /* All places are 0 if this sound is made in another way. */
    [[nodiscard]] PopDicePlaces findDice(uint32_t sound) const {
        constexpr uint32_t intensity = 0xefcd993d;
        constexpr uint8_t isMore = 2;
        constexpr uintptr_t nameAt = 20;
        constexpr uintptr_t howAt = 24;
        constexpr uintptr_t limitAt = 25;
        constexpr uintptr_t pauseAt = 14;
        constexpr int32_t mostPieces = 24;
        PopDicePlaces dice;
        uintptr_t piece = letGoOf(engineStore().placeOf(sound));
        for (int32_t i = 0; piece != 0 && i < mostPieces; i++) {
            if (kindOf(piece) == Piece::Delay) {
                dice.pause = piece + pauseAt;
            }
            if (kindOf(piece) == Piece::Set && dice.number == 0) {
                dice.number = numberIn(piece);
            }
            if (kindOf(piece) == Piece::Either && isLong(piece) && read<uint32_t>(piece + nameAt) == intensity) {
                dice.limit = piece + limitAt;
                const bool isIt = dice.number != 0 && read<uint8_t>(piece + howAt) == isMore &&
                                  isBetween(read<float>(dice.limit), 0.01F, 1.0F);
                return isIt ? dice : PopDicePlaces{};
            }
            piece = next(piece);
        }
        return {};
    }

  private:
    template <typename T> [[nodiscard]] T read(uintptr_t place) const { return store_.read<T>(place); }
    [[nodiscard]] Piece kindOf(uintptr_t place) const { return read<Piece>(place); }
    [[nodiscard]] bool isLong(uintptr_t piece) const { return read<uint8_t>(piece + 1) == 3; }

    /* Where the link at this place leads to, or 0. */
    [[nodiscard]] uintptr_t follow(uintptr_t link) const {
        constexpr uint32_t indexBits = 20;
        const auto to = read<uint32_t>(link);
        return to >> indexBits == SoundStore::sounds ? store_.placeOf(to) : 0;
    }

    /* Where this piece gives the first number its values, or 0. It is the same from 0 to 1 in all sounds. */
    [[nodiscard]] uintptr_t numberIn(uintptr_t piece) const {
        constexpr uint32_t randomNumber = 0xe326fbea;
        constexpr float half = 0.5F;
        constexpr uintptr_t first = 6;
        constexpr uintptr_t last = 64;
        for (uintptr_t at = piece + first; at < piece + last; at++) {
            const uintptr_t values = at + sizeof(uint32_t);
            if (read<uint32_t>(at) == randomNumber && read<float>(values) == half &&
                read<float>(values + sizeof(float)) == half) {
                return values;
            }
        }
        return 0;
    }

    /* These have their link after some numbers, and not each has all of them. */
    [[nodiscard]] uintptr_t afterPlay(uintptr_t piece, Piece kind) const {
        constexpr uintptr_t first = 12;
        constexpr uintptr_t last = 40;
        for (uintptr_t at = first; kindOf(piece) == Piece::Play && at < last; at++) {
            const uintptr_t to = follow(piece + at);
            if (to != 0 && kindOf(to) == kind) {
                return to;
            }
        }
        return 0;
    }

    [[nodiscard]] uintptr_t next(uintptr_t piece) const {
        constexpr uintptr_t shortLinkAt = 2;
        constexpr uintptr_t longLinkAt = 12;
        switch (kindOf(piece)) {
        case Piece::Play:
            return afterPlay(piece, Piece::Delay);
        case Piece::Delay:
        case Piece::Set:
        case Piece::Either:
        case Piece::Work:
        case Piece::Roll:
            return follow(piece + (isLong(piece) ? longLinkAt : shortLinkAt));
        default:
            return 0;
        }
    }

    /* There are five sounds, one for each reason to pop. This is the one for when the accelerator is let go. */
    [[nodiscard]] uintptr_t letGoOf(uintptr_t sound) const {
        constexpr uint32_t throttleRelease = 0xd09ae492;
        constexpr uintptr_t otherAt = 6;
        constexpr uintptr_t casesAt = 10;
        constexpr uintptr_t caseSize = 8; /* a link to the case, and one to what it plays */
        constexpr uintptr_t valueAt = 22;
        constexpr uintptr_t cases = 5;
        const uintptr_t either = next(afterPlay(sound, Piece::Set));
        const uintptr_t choose = kindOf(either) == Piece::Either ? follow(either + otherAt) : 0;
        for (uintptr_t i = 0; kindOf(choose) == Piece::Choose && i < cases; i++) {
            const uintptr_t link = choose + casesAt + (i * caseSize);
            const uintptr_t reason = follow(link);
            if (kindOf(reason) == Piece::Case && read<uint32_t>(reason + valueAt) == throttleRelease) {
                return follow(link + sizeof(uint32_t));
            }
        }
        return 0;
    }

    SoundStore store_ = soundStore();
};

PopDice diceAt(const PopDicePlaces &places) {
    const SoundStore store = soundStore();
    return {
        .middle = store.read<float>(places.number),
        .spread = store.read<float>(places.number + sizeof(float)),
        .limit = store.read<float>(places.limit),
        .pause = store.read<uint16_t>(places.pause),
    };
}

void setDice(const PopDicePlaces &places, const PopDice &dice) {
    const uintptr_t first = soundStore().first();
    memory::write<float>(first + places.number, dice.middle);
    memory::write<float>(first + places.number + sizeof(float), dice.spread);
    memory::write<float>(first + places.limit, dice.limit);
    memory::write<uint16_t>(first + places.pause, static_cast<uint16_t>(dice.pause));
}

uintptr_t flagsOf(uintptr_t engine) {
    return engine + menu::values::popFlags.get();
}

void setPopAnswer(uintptr_t engine, uint32_t answer) {
    const auto flags = memory::read<uint32_t>(flagsOf(engine));
    memory::write<uint32_t>(flagsOf(engine), (flags & ~popAnswer) | answer);
}

template <typename T> bool isSame(const T &one, const T &other) {
    return __builtin_memcmp(&one, &other, sizeof one) == 0;
}

} // namespace

EnginePops EnginePops::of(const Vehicle &vehicle) {
    EnginePops pops;
    const uintptr_t data = vehicle ? dataOf(vehicle, menu::addresses::vehicleData) : 0;
    const uintptr_t audio = data ? memory::readPointer(data + menu::values::vehicleAudio.get()) : 0;
    if (audio == 0 || memory::readPointer(audio + menu::values::audioOwner.get()) != vehicle.object()) {
        return pops;
    }
    auto *const find = menu::addresses::vehicleSoundFind.function<uintptr_t(uintptr_t, SoundSlot)>();
    const uintptr_t place = find ? find(audio + menu::values::audioSounds.get(), SoundSlot::Engine) : 0;
    const auto now = place ? memory::read<VehicleSound>(place) : VehicleSound{};
    if (now.voice == 0 || now.sound == 0 || memory::read<DataKind>(now.sound) != DataKind::EngineSound ||
        memory::readPointer(now.voice + menu::values::engineAudio.get()) != audio) {
        return pops;
    }
    const uintptr_t state = memory::readPointer(now.voice + menu::values::engineState.get());
    if (state != 0 && memory::read<uint32_t>(state + menu::values::popDone.get()) <= 1 &&
        isBetween(memory::read<float>(state + menu::values::popGas.get()), 0.0F, moreThanGas) &&
        isBetween(memory::read<float>(state + menu::values::popCharge.get()), 0.0F, 1.0F)) {
        pops.state_ = state;
        pops.data_ = now.sound;
    }
    return pops;
}

uint32_t EnginePops::last() const {
    return memory::read<uint32_t>(state_ + menu::values::popTime.get());
}

uint32_t EnginePops::clock() const {
    return memory::read<uint32_t>(state_ + menu::values::engineClock.get());
}

/* The engine pops once when the accelerator goes up, so this looks as if it had just been let go. */
void EnginePops::again(bool isGas) const {
    memory::write<float>(state_ + menu::values::popGas.get(), isGas ? moreThanGas : withGas);
    memory::write<float>(state_ + menu::values::popCharge.get(), 1.0F);
    memory::write<uint32_t>(state_ + menu::values::popDone.get(), 0);
}

/* The game sets both anew while the accelerator is held, and looks at them when it is let go. */
void EnginePops::quiet() const {
    memory::write<float>(state_ + menu::values::popCharge.get(), 0.0F);
    memory::write<uint32_t>(state_ + menu::values::popDone.get(), 1);
}

void FreePops::start(const EnginePops &pops, bool choosesSound) {
    stop();
    const uintptr_t first = engineStore().first();
    const uintptr_t limits = pops.data() + menu::values::popLimits.get();
    const auto own = memory::read<PopLimits>(limits);
    if (first != 0 && pops.data() > first && isBetween(own.gap, 0.01F, 1.0F) && isBetween(own.revs, 0.1F, 1.0F)) {
        place_ = pops.data() - first;
        own_ = own;
        ownAnswer_ = memory::read<uint32_t>(flagsOf(pops.data())) & popAnswer;
        memory::write<PopLimits>(limits, freeLimits);
        setPopAnswer(pops.data(), doesPop);
        if (choosesSound) {
            places_ = SoundPieces().findDice(memory::read<uint32_t>(pops.data() + menu::values::popSound.get()));
        }
        if (places_.number != 0) {
            ownDice_ = diceAt(places_);
            setDice_ = ownDice_;
        }
    }
}

void FreePops::choose(bool isBang) {
    if (places_.number != 0 && isSame(diceAt(places_), setDice_)) { /* or the game has moved its sounds */
        setDice_ = isBang ? bangDice : crackleDice;
        setDice(places_, setDice_);
    }
}

void FreePops::stop() {
    if (places_.number != 0 && isSame(diceAt(places_), setDice_)) {
        setDice(places_, ownDice_);
    }
    places_ = {};
    const uintptr_t first = place_ != 0 ? engineStore().first() : 0;
    const uintptr_t engine = first + place_;
    place_ = 0;
    if (first == 0 || memory::read<DataKind>(engine) != DataKind::EngineSound) {
        return;
    }
    const uintptr_t limits = engine + menu::values::popLimits.get();
    if (isSame(memory::read<PopLimits>(limits), freeLimits)) {
        memory::write<PopLimits>(limits, own_);
        setPopAnswer(engine, ownAnswer_);
    }
}
