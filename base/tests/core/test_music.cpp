#include "check.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

#include <cstring>

using namespace ol;

namespace {

constexpr uint16_t station = 64;
constexpr size_t blockSize = 256;

/* A sound of the game with a buffer for each of its two channels. */
struct Sound {
    alignas(8) uint8_t data[0x100] = {};

    explicit Sound(uint16_t number, uint16_t firstBuffer = 0, uint16_t channels = 2) {
        const uint16_t buffers[4] = {firstBuffer, static_cast<uint16_t>(firstBuffer + 1), 0xffff, 0xffff};
        std::memcpy(data + 0x8, buffers, sizeof buffers);
        std::memcpy(data + 0x34, &number, sizeof number);
        std::memcpy(data + 0x78, &channels, sizeof channels);
    }
};

struct SoundMixer {
    alignas(16) float buffers[4][blockSize];
    alignas(8) uint8_t manager[0x30] = {};
    void *managerPointer = manager;
    alignas(8) uint8_t clock[0x1550] = {};
    void *clockPointer = clock;
    MusicBox &box = test::game.host.shared->music;

    SoundMixer() {
        void *const first = buffers;
        std::memcpy(manager + 0x28, &first, sizeof first);
        test::put(addresses::soundBuffers, &managerPointer);
        test::put(addresses::soundClock, &clockPointer);
        for (uint32_t i = 0; i < MusicBox::ringSize; i++) {
            box.ring[i] = {.left = 16384, .right = -8192};
        }
        box.framesWritten = 1000;
        box.songCount = 2;
        std::strcpy(box.names[0], "First");
        std::strcpy(box.names[1], "Second");
        Music::replaceStation(station);
    }

    /* One step of the game's sound, which plays its own at 0.1. */
    void next() {
        uint32_t count = 0;
        std::memcpy(&count, clock + 0x1548, sizeof count);
        count++;
        std::memcpy(clock + 0x1548, &count, sizeof count);
        for (auto &buffer : buffers) {
            for (float &sample : buffer) {
                sample = 0.1F;
            }
        }
    }
};

} // namespace

TEST(playsMusicInPlaceOfAStation) {
    test::start();
    SoundMixer mixer;
    Sound radio(station);
    Sound other(station + 1, 2);
    mixer.next();
    ol_core_sound(&radio, true);
    ol_core_sound(&other, true);
    CHECK_EQUAL(mixer.buffers[0][0], 0.5F);
    CHECK_EQUAL(mixer.buffers[1][255], -0.25F);
    CHECK_EQUAL(mixer.buffers[2][0], 0.1F);
    CHECK_EQUAL(mixer.box.wanted.framesRead, 256U);

    mixer.next();
    Music::replaceStation(0);
    ol_core_sound(&radio, true);
    CHECK_EQUAL(mixer.buffers[0][0], 0.1F);
}

TEST(mixesBothSidesForOneChannel) {
    test::start();
    SoundMixer mixer;
    Sound radio(station, 0, 1);
    mixer.next();
    ol_core_sound(&radio, true);
    CHECK_EQUAL(mixer.buffers[0][0], 0.125F);
    CHECK_EQUAL(mixer.buffers[1][0], 0.1F);
}

TEST(givesTheMusicToOneSoundOnly) {
    test::start();
    SoundMixer mixer;
    Sound first(station);
    Sound second(station, 2);
    mixer.next();
    ol_core_sound(&first, true);
    ol_core_sound(&second, true);
    CHECK_EQUAL(mixer.buffers[0][0], 0.5F);
    CHECK_EQUAL(mixer.buffers[2][0], 0.0F);
    CHECK_EQUAL(mixer.box.wanted.framesRead, 256U);
}

TEST(leavesASoundWithoutSamplesAlone) {
    test::start();
    SoundMixer mixer;
    Sound radio(station);
    mixer.next();
    ol_core_sound(&radio, false);
    CHECK_EQUAL(mixer.buffers[0][0], 0.1F);
    CHECK_EQUAL(mixer.box.wanted.framesRead, 0U);
}

TEST(isSilentWhileThereIsNoMusic) {
    test::start();
    SoundMixer mixer;
    Sound radio(station);
    mixer.box.framesWritten = 100;
    mixer.next();
    ol_core_sound(&radio, true);
    CHECK_EQUAL(mixer.buffers[0][99], 0.5F);
    CHECK_EQUAL(mixer.buffers[0][100], 0.0F);
    CHECK_EQUAL(mixer.box.wanted.framesRead, 100U);

    mixer.box.framesWritten = 50; /* the loader dropped the rest of a song */
    mixer.next();
    ol_core_sound(&radio, true);
    CHECK_EQUAL(mixer.box.wanted.framesRead, 100U);

    mixer.box.framesWritten = 1000;
    Music::setPaused(true);
    mixer.next();
    ol_core_sound(&radio, true);
    CHECK_EQUAL(mixer.buffers[0][0], 0.0F);
    CHECK_EQUAL(mixer.box.wanted.framesRead, 100U);
}

TEST(tellsHowASongIsGoing) {
    test::start();
    const SoundMixer mixer;
    CHECK(Music::state() == Music::State::Stopped);
    CHECK_EQUAL(Music::songCount(), 2);
    CHECK_EQUAL(Music::songName(1), "Second");
    CHECK_EQUAL(Music::songName(2), "");

    Music::play(1);
    CHECK(Music::state() == Music::State::Loading);
    CHECK_EQUAL(mixer.box.wanted.song & 0xffffU, 2U);
    mixer.box.answer = {.songStart = 48000, .songSeconds = 200, .song = mixer.box.wanted.song};
    mixer.box.wanted.framesRead = 48000 * 11;
    CHECK(Music::state() == Music::State::Playing);
    CHECK_EQUAL(Music::time(), 10);
    CHECK_EQUAL(Music::length(), 200);

    Music::play(1);
    CHECK(Music::state() == Music::State::Loading);
    mixer.box.answer = {.state = MusicBox::SongState::Failed, .song = mixer.box.wanted.song};
    CHECK(Music::state() == Music::State::Failed);
    Music::stop();
    CHECK(Music::state() == Music::State::Stopped);
}

TEST(readsTheFolderAgain) {
    test::start();
    const SoundMixer mixer;
    CHECK(!Music::isReadingFolder());
    Music::readFolder();
    CHECK(Music::isReadingFolder());
    mixer.box.list = mixer.box.wanted.list;
    CHECK(!Music::isReadingFolder());
}
