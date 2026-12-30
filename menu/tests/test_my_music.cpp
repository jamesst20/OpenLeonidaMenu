#include "check.hpp"
#include "fake_keyboard.hpp"
#include "fake_radio.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "misc/my_music.hpp"
#include "ol/ol.hpp"

#include <set>
#include <string>
#include <vector>

using namespace ol;

namespace {

using PedVehicle = test::Recorded<natives::pedVehicle>;
using Station = test::Recorded<menu::natives::radioStation>;
using Title = test::Recorded<menu::natives::radioSongTitle>;
using Artist = test::Recorded<menu::natives::radioSongArtist>;

constexpr const char *rock = "Rock FM";
constexpr uint32_t ownStation = 0x3844b720;
constexpr uint64_t rockPlace = 0;
constexpr uint64_t ownPlace = 1;

std::vector<uint32_t> tuned;

/* The radio changes to the station that it is asked for. */
void tune(NativeContext *context) {
    tuned.push_back(memory::read<uint32_t>(context->args[0].u + 0xc));
    Station::result = tuned.back() == ownStation ? ownPlace : rockPlace;
    context->result[0].u = 1;
}

struct MusicPage {
    FakeRadio radio;
    MusicBox &box = test::game.host.shared->music;

    MusicPage() {
        radio.addStation(rock);
        radio.addHiddenStation(ownStation, 64);
        tuned.clear();
        PedVehicle::use();
        Station::use();
        Station::result = rockPlace;
        test::put(menu::natives::headphonesRequest, tune);
        test::putRest(needs<myMusicNeeds>);
    }

    void addSongs(std::initializer_list<const char *> names) const {
        box.stations.count = 1;
        for (const char *const name : names) {
            std::strcpy(box.names[box.songCount++], name);
        }
    }

    void addSong(const char *name, const char *title, const char *artist) const {
        std::strcpy(box.tags[box.songCount].title, title);
        std::strcpy(box.tags[box.songCount].artist, artist);
        addSongs({name});
    }

    static void open() {
        test::openMenu();
        CHECK(rows::choose("Screen & sound"));
        CHECK(rows::choose("Radio & my music"));
        CHECK(rows::choose("My music"));
    }

    /* What the loader does with the song that was asked for. */
    void answer(MusicBox::SongState state) const {
        box.answer = {.songSeconds = 100, .state = state, .song = box.wanted.song};
        test::frame();
    }

    [[nodiscard]] uint32_t song() const { return box.wanted.song & 0xffffU; }
};

} // namespace

TEST(playsMyMusicOnAStationOfItsOwn) {
    test::start();
    const MusicPage page;
    page.addSongs({"First", "Second"});
    MusicPage::open();
    CHECK(page.radio.isHidden(ownPlace));
    CHECK(rows::choose("My music on the radio"));
    CHECK_EQUAL(tuned.back(), ownStation);
    CHECK(!page.radio.isHidden(ownPlace));
    CHECK_EQUAL(page.song(), 1U);
    page.answer(MusicBox::SongState::Playing);
    CHECK(test::shows("First"));
    CHECK(test::shows("0:00 / 1:40"));

    page.answer(MusicBox::SongState::Ended);
    CHECK_EQUAL(page.song(), 2U);
    page.answer(MusicBox::SongState::Ended);
    CHECK_EQUAL(page.song(), 1U);
    CHECK(rows::choose("Previous song"));
    CHECK_EQUAL(page.song(), 2U);

    CHECK(rows::choose("My music on the radio"));
    test::frames(2);
    CHECK_EQUAL(page.song(), 0U);
    CHECK_EQUAL(tuned.back(), textKeyOf(rock));
    CHECK(page.radio.isHidden(ownPlace));
}

TEST(startsMyMusicWithTheChosenSong) {
    test::start();
    const MusicPage page;
    page.addSongs({"First", "Second", "Third"});
    MusicPage::open();
    CHECK(rows::choose("Choose a song"));
    CHECK(rows::choose("Second"));
    CHECK_EQUAL(tuned.back(), ownStation);
    CHECK_EQUAL(page.song(), 2U);
    page.answer(MusicBox::SongState::Ended);
    CHECK_EQUAL(page.song(), 3U);
    test::press(buttons::circle);
    CHECK(rows::choose("My music on the radio"));
    test::frames(2);
}

TEST(startsWithASongThatWasFound) {
    test::start();
    const MusicPage page;
    fake::Keyboard::use();
    page.addSongs({"First", "Second", "Third"});
    MusicPage::open();
    CHECK(rows::choose("Choose a song"));
    test::press(buttons::r3);
    fake::Keyboard::confirm("second");
    test::press(buttons::cross);
    CHECK_EQUAL(page.song(), 2U);
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(rows::choose("My music on the radio"));
    test::frames(2);
}

TEST(showsTheTitleAndTheArtistOfASong) {
    test::start();
    const MusicPage page;
    fake::Keyboard::use();
    page.addSong("01", "My Song", "The Band");
    page.addSongs({"Other Band - Other", "Third"});
    MusicPage::open();
    CHECK(rows::choose("Choose a song"));
    CHECK(rows::select("My Song"));
    CHECK(test::shows("The Band"));
    test::press(buttons::r3);
    fake::Keyboard::confirm("band song");
    CHECK(test::shows("My Song"));
    CHECK(!test::shows("Other Band - Other"));
    test::press(buttons::cross);
    CHECK_EQUAL(page.song(), 1U);
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(test::shows("My Song"));
    CHECK(test::shows("The Band"));
    CHECK(rows::choose("Next song"));
    CHECK(test::shows("Other"));
    CHECK(test::shows("Other Band"));
    CHECK(rows::choose("My music on the radio"));
    test::frames(2);
}

TEST(leavesOutSongsThatDoNotWork) {
    test::start();
    const MusicPage page;
    page.addSongs({"First", "Second"});
    MusicPage::open();
    CHECK(rows::choose("My music on the radio"));
    test::frame();
    page.answer(MusicBox::SongState::Failed);
    CHECK_EQUAL(page.song(), 2U);
    page.answer(MusicBox::SongState::Failed);
    CHECK_EQUAL(test::game.message, "None of the songs can be played.");
    test::frames(2);
    CHECK_EQUAL(page.song(), 0U);
    CHECK(page.radio.isHidden(ownPlace));
}

TEST(shufflesEachSongOnce) {
    test::start();
    const MusicPage page;
    page.addSongs({"A", "B", "C", "D", "E"});
    MusicPage::open();
    CHECK(rows::choose("Shuffle"));
    CHECK(rows::choose("My music on the radio"));
    test::frame();
    std::set<uint32_t> played;
    for (int32_t i = 0; i < 5; i++) {
        played.insert(page.song());
        page.answer(MusicBox::SongState::Ended);
    }
    CHECK_EQUAL(played.size(), 5U);
    CHECK(rows::choose("Shuffle"));
    CHECK(rows::choose("My music on the radio"));
    test::frames(2);
}

TEST(findsTheSongAgainAfterTheFolderChanged) {
    test::start();
    const MusicPage page;
    page.addSongs({"B", "C"});
    MusicPage::open();
    CHECK(rows::choose("My music on the radio"));
    test::frame();
    page.answer(MusicBox::SongState::Playing);
    CHECK(rows::choose("Look for new songs"));
    page.box.songCount = 0;
    page.answer(MusicBox::SongState::Playing); /* a frame while the loader still writes */
    page.addSongs({"A", "B", "C"});
    page.box.list = page.box.wanted.list;
    test::frame();
    page.answer(MusicBox::SongState::Ended);
    CHECK_EQUAL(page.song(), 3U);
    CHECK(rows::choose("My music on the radio"));
    test::frames(2);
}

TEST(asksForSongsInTheFolder) {
    test::start();
    const MusicPage page;
    MusicPage::open();
    CHECK(rows::choose("My music on the radio"));
    CHECK_EQUAL(test::game.message, std::string("Put songs into ") + files::music + " first.");
    CHECK(tuned.empty());
    CHECK(rows::choose("Choose a song"));
    CHECK(test::shows("No songs"));
}

TEST(turnsTheRadioOffAgainWhenItWasOff) {
    test::start();
    const MusicPage page;
    page.addSongs({"First"});
    Station::result = 255;
    MusicPage::open();
    CHECK(rows::choose("My music on the radio"));
    CHECK_EQUAL(tuned.back(), ownStation);
    test::frame();
    CHECK(rows::choose("My music on the radio"));
    CHECK_EQUAL(tuned.back(), 0U);
    test::frames(2);
    CHECK(page.radio.isHidden(ownPlace));
}

TEST(goesBackToMyMusicForAChosenSong) {
    test::start();
    const MusicPage page;
    page.addSongs({"First", "Second"});
    MusicPage::open();
    CHECK(rows::choose("My music on the radio"));
    test::frame();
    Station::result = rockPlace;
    CHECK(rows::choose("Choose a song"));
    CHECK(rows::choose("Second"));
    CHECK_EQUAL(tuned.size(), 2U);
    CHECK_EQUAL(tuned.back(), ownStation);
    test::press(buttons::circle);
    CHECK(rows::choose("My music on the radio"));
    test::frames(2);
}

TEST(showsTheNameOfMySongInTheGame) {
    test::start();
    MusicPage page;
    page.radio.addSongText(2002, "Hidden Song", "Hidden Band");
    page.addSongs({"The Band - My Song", "Other"});
    page.addSong("Wrong - Name", "Third Song", "Third Band");
    Title::use();
    Artist::use();
    Title::result = textKeyOf("2002S");
    Artist::result = textKeyOf("2002A");
    MusicPage::open();
    CHECK(rows::choose("Choose a song"));
    CHECK(rows::choose("The Band - My Song"));
    test::press(buttons::circle);
    test::frames(2);
    CHECK_EQUAL(gameText(textKeyOf("2002S")), "My Song");
    CHECK_EQUAL(gameText(textKeyOf("2002A")), "The Band");
    CHECK(rows::choose("Next song"));
    test::frame();
    CHECK_EQUAL(gameText(textKeyOf("2002S")), "Other");
    CHECK_EQUAL(gameText(textKeyOf("2002A")), "");
    CHECK(rows::choose("Next song"));
    test::frame();
    CHECK_EQUAL(gameText(textKeyOf("2002S")), "Third Song");
    CHECK_EQUAL(gameText(textKeyOf("2002A")), "Third Band");

    Station::result = rockPlace;
    test::frame();
    CHECK_EQUAL(gameText(textKeyOf("2002S")), "Hidden Song");
    CHECK_EQUAL(gameText(textKeyOf("2002A")), "Hidden Band");
    CHECK(rows::choose("My music on the radio"));
    test::frames(2);
}
