#include "core/music.hpp"

#include "core/atomic.hpp"
#include "core/host.hpp"
#include "ol/memory.hpp"

namespace ol {

namespace {

constexpr uint32_t blockSize = 256; /* what a sound makes at a time */

Atomic<uint16_t> replaced; /* the number of a station, 0 for none */
Atomic<bool> isPaused;

MusicBox &box() {
    return host()->shared->music;
}

template <typename T> T load(const T &place) {
    T value;
    __atomic_load(&place, &value, __ATOMIC_ACQUIRE);
    return value;
}

template <typename T> void store(T &place, T value) {
    __atomic_store_n(&place, value, __ATOMIC_RELEASE);
}

/* --- On the audio threads -------------------------------------------------------------------- */

/* The next part of the music. Several sounds of a station can play at once, so only the first one to ask gets it. */
class MusicReader {
  public:
    using Block = SoundFrame[blockSize];

    /* nullptr for all others, which are silent then. */
    const Block *next() {
        constexpr uintptr_t countAt = 0x1548;
        const Gate::Pass pass = gate_.enter();
        const uintptr_t clock = memory::readPointer(addresses::soundClock.get());
        const auto count = clock ? memory::read<uint32_t>(clock + countAt) : 0;
        if (!pass || count == lastCount_) {
            return nullptr;
        }
        lastCount_ = count;
        read();
        return &block_;
    }

    void reset() {
        gate_.reset();
        lastCount_ = 0;
    }

  private:
    void read() {
        MusicBox &music = box();
        const uint32_t place = music.wanted.framesRead;
        /* Negative for a moment when the loader drops the rest of a song. */
        const auto ready = static_cast<int32_t>(load(music.framesWritten) - place);
        const uint32_t size =
            isPaused.load() ? 0 : static_cast<uint32_t>(clamp<int32_t>(ready, 0, static_cast<int32_t>(blockSize)));
        for (uint32_t i = 0; i < blockSize; i++) {
            block_[i] = i < size ? music.ring[(place + i) % MusicBox::ringSize] : SoundFrame{};
        }
        store(music.wanted.framesRead, place + size);
    }

    Gate gate_;
    uint32_t lastCount_ = 0;
    Block block_ = {};
};

MusicReader reader;

/* The samples that a sound made for one channel, or nullptr when it has none. */
float *samplesOf(uint16_t buffer) {
    constexpr uint16_t none = 0xffff;
    constexpr uintptr_t buffersAt = 0x28;
    constexpr size_t bufferSize = blockSize * sizeof(float);
    const uintptr_t first = memory::readPointer(memory::follow(addresses::soundBuffers.get(), buffersAt));
    const uintptr_t place = first + (buffer * bufferSize);
    const bool isThere = buffer != none && first != 0 && memory::isReadable(place, bufferSize);
    return isThere ? reinterpret_cast<float *>(place) : nullptr;
}

float sampleOf(const SoundFrame &frame, int32_t channel, int32_t channels) {
    constexpr float loudest = 32768.0F;
    if (channels == 1) {
        return static_cast<float>(frame.left + frame.right) / (2 * loudest);
    }
    return static_cast<float>(channel % 2 == 0 ? frame.left : frame.right) / loudest;
}

} // namespace

void playMusicInto(uintptr_t sound) {
    constexpr int32_t mostChannels = 4;
    constexpr uintptr_t buffersAt = 0x8;
    constexpr uintptr_t stationAt = 0x34;
    constexpr uintptr_t channelsAt = 0x78;

    const uint16_t station = replaced.load();
    if (station == 0 || memory::read<uint16_t>(sound + stationAt) != station) {
        return;
    }
    const auto channels = clamp<int32_t>(memory::read<uint16_t>(sound + channelsAt), 0, mostChannels);
    const MusicReader::Block *const music = reader.next();
    for (int32_t channel = 0; channel < channels; channel++) {
        const uintptr_t place = sound + buffersAt + (static_cast<uintptr_t>(channel) * sizeof(uint16_t));
        float *const samples = samplesOf(memory::read<uint16_t>(place));
        for (uint32_t i = 0; samples && i < blockSize; i++) {
            samples[i] = music ? sampleOf((*music)[i], channel, channels) : 0.0F;
        }
    }
}

void resetMusic() {
    reader.reset();
    replaced.store(0);
    isPaused.store(false);
}

/* --- For the menu ---------------------------------------------------------------------------- */

namespace {

constexpr uint32_t songBits = 16;
constexpr uint32_t songMask = (1U << songBits) - 1;

/* The same song again is another request. */
void ask(uint32_t song) {
    const uint32_t number = (box().wanted.song >> songBits) + 1;
    store(box().wanted.song, (number << songBits) | song);
}

bool isAnswered() {
    return load(box().answer.song) == box().wanted.song;
}

} // namespace

void Music::readFolder() {
    store(box().wanted.list, box().wanted.list + 1);
}

bool Music::isReadingFolder() {
    return load(box().list) != box().wanted.list;
}

int32_t Music::songCount() {
    return static_cast<int32_t>(load(box().songCount));
}

const char *Music::songName(int32_t song) {
    return song >= 0 && song < songCount() ? box().names[song] : "";
}

void Music::play(int32_t song) {
    if (song >= 0 && song < songCount()) {
        ask(static_cast<uint32_t>(song) + 1);
    }
}

void Music::stop() {
    if ((box().wanted.song & songMask) != 0) {
        ask(0);
    }
}

void Music::setPaused(bool paused) {
    isPaused.store(paused);
}

Music::State Music::state() {
    if ((box().wanted.song & songMask) == 0) {
        return State::Stopped;
    }
    if (!isAnswered()) {
        return State::Loading;
    }
    switch (load(box().answer.state)) {
    case MusicBox::SongState::Ended:
        return State::Ended;
    case MusicBox::SongState::Failed:
        return State::Failed;
    default:
        return State::Playing;
    }
}

int32_t Music::time() {
    if (state() != State::Playing && state() != State::Ended) {
        return 0;
    }
    const auto frames = static_cast<int32_t>(load(box().wanted.framesRead) - box().answer.songStart);
    return clamp<int32_t>(frames, 0, INT32_MAX) / static_cast<int32_t>(MusicBox::rate);
}

int32_t Music::length() {
    return isAnswered() ? static_cast<int32_t>(box().answer.songSeconds) : 0;
}

void Music::replaceStation(uint16_t number) {
    replaced.store(number);
}

} // namespace ol
