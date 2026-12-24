#include "check.hpp"
#include "wave_file.hpp"

#include "ol_loader/log.hpp"
#include "ol_loader/music_player.hpp"

#include <cstring>
#include <memory>

using namespace ol;
using namespace ol::loader;

/* The game is this program. */
bool Process::readBytes(uint64_t address, std::span<uint8_t> out) const {
    std::memcpy(out.data(), reinterpret_cast<const void *>(address), out.size());
    return true;
}

bool Process::write(uint64_t address, Bytes bytes) const {
    std::memcpy(reinterpret_cast<void *>(address), bytes.data(), bytes.size());
    return true;
}

void ol::loader::detail::logLine(const char * /*line*/) {}

namespace {

/* What the core does. */
struct Listener {
    std::unique_ptr<MusicBox> box = std::make_unique<MusicBox>();
    uint32_t requests = 0;

    [[nodiscard]] uint64_t address() const { return reinterpret_cast<uint64_t>(box.get()); }

    void ask(uint32_t song) { box->wanted.song = (++requests << 16U) | song; }

    std::vector<int16_t> hear() {
        std::vector<int16_t> heard;
        for (; box->wanted.framesRead != box->framesWritten; box->wanted.framesRead++) {
            heard.push_back(box->ring[box->wanted.framesRead % MusicBox::ringSize].left);
        }
        return heard;
    }
};

std::vector<int16_t> steady(int16_t sample, size_t frames) {
    return std::vector<int16_t>(frames * 2, sample);
}

} // namespace

TEST(namesTheSongsForTheCore) {
    const SongFolder folder;
    const std::string longName(62, 'x');
    folder.write("One.wav", "");
    folder.write(longName + "\xc3\xa9t\xc3\xa9.wav", "");
    const Listener listener;
    MusicPlayer player(Process(1), listener.address(), folder.path());
    player.poll();
    CHECK_EQUAL(listener.box->songCount, 2U);
    CHECK_EQUAL(listener.box->names[0], "One");
    CHECK_EQUAL(listener.box->names[1], longName);

    folder.write("Another.wav", "");
    player.poll();
    CHECK_EQUAL(listener.box->songCount, 2U);
    listener.box->wanted.list++;
    player.poll();
    CHECK_EQUAL(listener.box->songCount, 3U);
    CHECK_EQUAL(listener.box->list, listener.box->wanted.list);
}

TEST(playsASongToItsEnd) {
    const SongFolder folder;
    const size_t length = (MusicBox::ringSize * 5) / 2;
    folder.write("a.wav", {}, steady(1000, length));
    Listener listener;
    MusicPlayer player(Process(1), listener.address(), folder.path());
    listener.ask(1);
    player.poll();
    CHECK(player.isPlaying());
    CHECK_EQUAL(listener.box->answer.song, listener.box->wanted.song);
    CHECK_EQUAL(listener.box->framesWritten, uint32_t{MusicBox::ringSize});

    std::vector<int16_t> heard;
    while (player.isPlaying()) {
        for (const int16_t sample : listener.hear()) {
            heard.push_back(sample);
        }
        player.poll();
    }
    for (const int16_t sample : listener.hear()) {
        heard.push_back(sample);
    }
    CHECK_EQUAL(heard.size(), length);
    CHECK_EQUAL(heard.front(), 1000);
    CHECK_EQUAL(heard.back(), 1000);
    CHECK(listener.box->answer.state == MusicBox::SongState::Ended);
}

TEST(startsTheNextSongWithoutAGap) {
    const SongFolder folder;
    folder.write("a.wav", {}, steady(1000, 100));
    folder.write("b.wav", {}, steady(2000, 100));
    Listener listener;
    MusicPlayer player(Process(1), listener.address(), folder.path());
    listener.ask(1);
    player.poll();
    listener.ask(2);
    player.poll();
    CHECK_EQUAL(listener.box->answer.songStart, 100U);
    const std::vector<int16_t> heard = listener.hear();
    CHECK_EQUAL(heard.size(), 200U);
    CHECK_EQUAL(heard[99], 1000);
    CHECK_EQUAL(heard[100], 2000);
}

TEST(dropsTheRestOfASongThatIsSkipped) {
    const SongFolder folder;
    folder.write("a.wav", {}, steady(1000, size_t{MusicBox::ringSize} * 2));
    folder.write("b.wav", {}, steady(2000, 100));
    Listener listener;
    MusicPlayer player(Process(1), listener.address(), folder.path());
    listener.ask(1);
    player.poll();
    listener.box->wanted.framesRead = 500;
    listener.ask(2);
    player.poll();
    CHECK_EQUAL(listener.box->answer.songStart, 500U);
    const std::vector<int16_t> heard = listener.hear();
    CHECK_EQUAL(heard.size(), 100U);
    CHECK_EQUAL(heard[0], 2000);
}

TEST(stopsAndSaysWhatDoesNotWork) {
    const SongFolder folder;
    folder.write("a.wav", {}, steady(1000, size_t{MusicBox::ringSize} * 2));
    folder.write("bad.wav", "nothing");
    Listener listener;
    MusicPlayer player(Process(1), listener.address(), folder.path());
    listener.ask(1);
    player.poll();
    listener.ask(0);
    player.poll();
    CHECK(!player.isPlaying());
    CHECK(listener.hear().empty());

    for (const uint32_t song : {2U, 3U}) {
        listener.ask(song);
        player.poll();
        CHECK(listener.box->answer.state == MusicBox::SongState::Failed);
        CHECK_EQUAL(listener.box->answer.song, listener.box->wanted.song);
    }
}
