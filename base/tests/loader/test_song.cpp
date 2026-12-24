#include "check.hpp"
#include "wave_file.hpp"

#include "ol_loader/song.hpp"

#include <cmath>

using namespace ol;
using namespace ol::loader;

namespace {

std::vector<SoundFrame> readAll(Song &song) {
    std::vector<SoundFrame> all;
    std::vector<SoundFrame> part(1000);
    size_t count = part.size();
    while (count == part.size()) {
        count = song.read(part);
        all.insert(all.end(), part.begin(), part.begin() + static_cast<std::ptrdiff_t>(count));
    }
    return all;
}

} // namespace

TEST(readsASongAsItIs) {
    const SongFolder folder;
    folder.write("a.wav", {.rate = 48000}, {100, -100, 200, -200, 300, -300});
    std::optional<Song> song = Song::open(folder.path("a.wav"));
    CHECK(song.has_value());
    const std::vector<SoundFrame> frames = readAll(*song);
    CHECK_EQUAL(frames.size(), 3U);
    CHECK_EQUAL(frames[1].left, 200);
    CHECK_EQUAL(frames[2].right, -300);
}

TEST(playsOneChannelOnBothSides) {
    const SongFolder folder;
    folder.write("a.wav", {.channels = 1, .rate = 48000}, {100, 200});
    std::optional<Song> song = Song::open(folder.path("a.wav"));
    CHECK(song.has_value());
    const std::vector<SoundFrame> frames = readAll(*song);
    CHECK_EQUAL(frames.size(), 2U);
    CHECK_EQUAL(frames[1].left, 200);
    CHECK_EQUAL(frames[1].right, 200);
}

/* A tone must stay the same tone, and as long as it was. */
TEST(changesTheRateOfASong) {
    constexpr uint32_t rate = 44100;
    constexpr double tone = 440.0 * 2.0 * M_PI;
    std::vector<int16_t> samples;
    for (uint32_t i = 0; i < rate; i++) {
        const auto sample = static_cast<int16_t>(std::lround(10000.0 * std::sin(tone * i / rate)));
        samples.insert(samples.end(), {sample, sample});
    }
    const SongFolder folder;
    folder.write("a.wav", {.rate = rate}, samples);
    std::optional<Song> song = Song::open(folder.path("a.wav"));
    CHECK(song.has_value());
    CHECK_EQUAL(song->seconds(), 1U);
    const std::vector<SoundFrame> frames = readAll(*song);
    CHECK(std::abs(static_cast<int32_t>(frames.size()) - 48000) <= 2);
    double worst = 0.0;
    for (size_t i = 10; i + 10 < frames.size(); i++) {
        worst = std::max(worst, std::abs(frames[i].left - (10000.0 * std::sin(tone * static_cast<double>(i) / 48000))));
    }
    CHECK(worst < 5.0);
}

TEST(refusesDamagedFiles) {
    const SongFolder folder;
    folder.write("empty.wav", "");
    folder.write("text.wav", "this is not a song, but it is long enough");
    folder.write("cut.wav", "RIFF____WAVEfmt ");
    folder.write("a.wav", {.channels = 0, .rate = 48000}, {1, 2});
    for (const char *const name : {"empty.wav", "text.wav", "cut.wav", "a.wav", "missing.wav"}) {
        CHECK(!Song::open(folder.path(name)).has_value());
    }
}

TEST(endsWhereTheFileIsCutOff) {
    const SongFolder folder;
    std::string file = waveFile({.rate = 48000}, {1, 2, 3, 4, 5, 6});
    file.resize(file.size() - 5);
    folder.write("a.wav", file);
    std::optional<Song> song = Song::open(folder.path("a.wav"));
    CHECK(song.has_value());
    CHECK_EQUAL(readAll(*song).size(), 1U);
}

TEST(listsTheSongsOfAFolder) {
    const SongFolder folder;
    for (const char *const name : {"b.WAV", "a.wav", "C.wav", "notes.txt", "._a.wav", ".wav"}) {
        folder.write(name, "");
    }
    const std::vector<std::string> songs = songsIn(folder.path());
    CHECK_EQUAL(songs.size(), 3U);
    CHECK_EQUAL(songs[0], "a.wav");
    CHECK_EQUAL(songs[1], "b.WAV");
    CHECK_EQUAL(songs[2], "C.wav");
    CHECK(songsIn(folder.path("missing")).empty());
}
