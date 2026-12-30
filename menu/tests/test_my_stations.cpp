#include "check.hpp"
#include "fake_radio.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "misc/misc.hpp"
#include "misc/my_music.hpp"
#include "misc/my_stations.hpp"
#include "ol/ol.hpp"

#include <map>
#include <string>
#include <vector>

using namespace ol;

namespace {

using PedVehicle = test::Recorded<natives::pedVehicle>;
using Station = test::Recorded<menu::natives::radioStation>;

/* The stations of the game that make room for those of the player. */
constexpr uint32_t carriers[] = {0x3844b720, 0x1832c067, 0x13302f6d};
constexpr uint64_t rockPlace = 0;
constexpr uint64_t firstPlace = 1;
constexpr int32_t enoughFrames = 20;

std::vector<uint32_t> tuned;
bool isWheelHeld; /* then the radio plays what the wheel is on */

void tune(NativeContext *context) {
    tuned.push_back(memory::read<uint32_t>(context->args[0].u + 0xc));
    context->result[0].u = 1;
    if (isWheelHeld) {
        return;
    }
    const auto *const carrier = std::ranges::find(carriers, tuned.back());
    Station::result =
        carrier != std::end(carriers) ? firstPlace + static_cast<uint64_t>(carrier - carriers) : rockPlace;
}

/* Longer than the menu waits for the radio. */
constexpr int32_t longTime = 400;

struct Folder {
    std::string name;
    std::vector<std::string> songs;
    uint32_t picture = 0;
};

struct Stations {
    FakeRadio radio;
    MusicBox &box = test::game.host.shared->music;
    std::vector<Folder> folders;

    explicit Stations(std::vector<Folder> found) : folders(std::move(found)) {
        radio.addStation("Rock FM");
        uint16_t number = 64;
        for (const uint32_t carrier : carriers) {
            radio.addHiddenStation(carrier, number++);
        }
        tuned.clear();
        isWheelHeld = false;
        PedVehicle::use();
        Station::use();
        Station::result = rockPlace;
        test::put(menu::natives::headphonesRequest, tune);
        test::putRest(needs<myMusicNeeds>);
        test::frame(); /* before the loader has read anything */
        read();
    }

    /* What the loader does when it is asked for the folders or the songs. */
    void read() const {
        box.songCount = 0;
        box.stations.count = static_cast<uint32_t>(folders.size());
        for (size_t i = 0; i < folders.size(); i++) {
            StationBox::Station &station = box.stations.stations[i];
            std::strcpy(station.name, folders[i].name.c_str());
            station.songCount = static_cast<uint32_t>(folders[i].songs.size());
            station.picture = folders[i].picture;
        }
        if (box.wanted.station < folders.size()) {
            for (const std::string &song : folders[box.wanted.station].songs) {
                std::strcpy(box.names[box.songCount++], song.c_str());
            }
        }
        box.list = box.wanted.list;
    }

    /* As often as the menu asks. */
    void run() const {
        for (int32_t i = 0; i < 4; i++) {
            test::frame();
            if (box.list != box.wanted.list) {
                read();
            }
            if (box.answer.song != box.wanted.song) {
                box.answer = {.songSeconds = 100, .state = MusicBox::SongState::Playing, .song = box.wanted.song};
            }
        }
    }

    /* The loader does not answer in this time. */
    static void turnWheel(uint64_t place, int32_t frames) {
        isWheelHeld = true;
        Station::result = place;
        test::frames(frames);
    }

    [[nodiscard]] bool isPlaying(const char *name) const { return song() == name && !radio.hasItsOwnTiles(); }

    void open() const {
        run();
        test::openMenu();
        CHECK(rows::choose("My music"));
    }

    void turnOff() const {
        CHECK(rows::choose("My music on the radio"));
        run();
        CHECK(radio.hasItsOwnTiles());
    }

    [[nodiscard]] std::string song() const {
        const uint32_t song = box.wanted.song & 0xffffU;
        return song != 0 ? box.names[song - 1] : "";
    }
};

const std::vector<Folder> threeFolders = {
    {.name = "", .songs = {"One", "Two"}},
    {.name = "Jazz", .songs = {"Blue"}, .picture = 7},
    {.name = "Techno", .songs = {"Beat", "Bass", "Bell"}},
};

} // namespace

TEST(putsMyStationsOnTheRadioWheel) {
    test::start();
    Stations stations(threeFolders);
    stations.folders.pop_back();
    stations.read();
    stations.open();
    CHECK_EQUAL(stations.radio.tiles().size(), 1U);
    const uint32_t before = stations.radio.orderOf(1);
    const CodeHookBox::Request &hook = test::game.host.shared->codeHooks.requests[0];
    uint8_t place = 0;
    test::put(addresses::textureImageMade, &place);
    CHECK(hook.state == CodeHookBox::State::Free);

    CHECK(rows::choose("My music on the radio"));
    stations.run();
    CHECK_EQUAL(tuned.back(), carriers[0]);
    CHECK_EQUAL(gameText(carriers[0]), "My music");
    CHECK_EQUAL(gameText(carriers[1]), "Jazz");
    CHECK(gameText(carriers[2]) == nullptr);
    CHECK(hook.state == CodeHookBox::State::Asked);
    CHECK(!stations.radio.isHidden(1));
    CHECK(!stations.radio.isHidden(2));
    CHECK(stations.radio.isHidden(3));
    CHECK(stations.radio.orderOf(1) < stations.radio.orderOf(2));
    const std::vector<FakeRadio::Tile> tiles = stations.radio.tiles();
    CHECK_EQUAL(tiles.size(), 3U);
    CHECK_EQUAL(tiles[0].station, textKeyOf("Rock FM"));
    CHECK_EQUAL(tiles[1].station, carriers[0]);
    CHECK_EQUAL(tiles[1].picture, 0U);
    CHECK_EQUAL(tiles[2].nameKey, carriers[1]);
    CHECK_EQUAL(tiles[2].picture, Music::stationPicture(1));
    CHECK(tiles[2].picture != 0);

    stations.turnOff();
    CHECK(stations.radio.isHidden(1));
    test::remove(addresses::textureImageMade);
    CHECK(stations.radio.isHidden(2));
    CHECK_EQUAL(stations.radio.orderOf(1), before);
    CHECK(gameText(carriers[0]) == nullptr);
}

TEST(changesMyStationInTheMenu) {
    test::start();
    const Stations stations(threeFolders);
    stations.open();
    CHECK(rows::choose("My music on the radio"));
    stations.run();
    CHECK_EQUAL(stations.song(), "One");

    CHECK(rows::select("Station"));
    test::press(buttons::padRight);
    CHECK_EQUAL(tuned.back(), carriers[1]);
    stations.run();
    CHECK_EQUAL(stations.song(), "Blue");
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    stations.run();
    CHECK_EQUAL(tuned.back(), carriers[2]);
    CHECK_EQUAL(stations.song(), "Beat");
    stations.turnOff();
    CHECK_EQUAL(stations.song(), "");
    CHECK_EQUAL(tuned.back(), textKeyOf("Rock FM"));
}

TEST(showsTitleAndArtistOnEachStation) {
    using Title = test::Recorded<menu::natives::radioSongTitle>;
    using Artist = test::Recorded<menu::natives::radioSongArtist>;
    test::start();
    Stations stations(threeFolders);
    stations.radio.addSongText(2002, "Hidden Song", "Hidden Band");
    Title::use();
    Artist::use();
    Title::result = textKeyOf("2002S");
    Artist::result = textKeyOf("2002A");
    stations.open();
    CHECK(rows::choose("My music on the radio"));
    stations.run();
    CHECK_EQUAL(gameText(textKeyOf("2002S")), "One");

    /* Nothing until the loader has read the songs. */
    Stations::turnWheel(firstPlace + 1, 2);
    CHECK_EQUAL(gameText(textKeyOf("2002S")), "");
    CHECK_EQUAL(gameText(textKeyOf("2002A")), "");
    Stations::turnWheel(firstPlace, 2);
    CHECK_EQUAL(gameText(textKeyOf("2002S")), "One");
    isWheelHeld = false;

    std::strcpy(stations.box.tags[0].title, "So Blue");
    std::strcpy(stations.box.tags[0].artist, "The Trio");
    Station::result = firstPlace + 1;
    test::frames(enoughFrames);
    stations.run();
    test::frame();
    CHECK_EQUAL(gameText(textKeyOf("2002S")), "So Blue");
    CHECK_EQUAL(gameText(textKeyOf("2002A")), "The Trio");
    CHECK(test::shows("The Trio"));
    CHECK(rows::choose("Choose a song"));
    CHECK(test::shows("So Blue"));
    test::press(buttons::circle);
    stations.turnOff();
    CHECK_EQUAL(gameText(textKeyOf("2002S")), "Hidden Song");
}

TEST(followsTheRadioWheel) {
    test::start();
    const Stations stations(threeFolders);
    stations.open();
    CHECK(rows::choose("My music on the radio"));
    stations.run();

    /* One that is only passed on the way does not change anything. */
    const uint32_t song = stations.box.wanted.song;
    Station::result = firstPlace + 1;
    test::frames(5);
    Station::result = firstPlace;
    test::frames(enoughFrames);
    CHECK_EQUAL(stations.box.wanted.song, song);

    Station::result = firstPlace + 2;
    test::frames(enoughFrames);
    stations.run();
    CHECK_EQUAL(stations.song(), "Beat");
    CHECK_EQUAL(tuned.size(), 1U); /* the wheel has done that already */

    Station::result = rockPlace;
    test::frames(enoughFrames);
    CHECK_EQUAL(stations.song(), "Beat"); /* it waits there */
    stations.turnOff();
}

TEST(followsQuickStepsOnTheRadioWheel) {
    test::start();
    const Stations stations(threeFolders);
    stations.open();
    CHECK(rows::choose("My music on the radio"));
    stations.run();

    Stations::turnWheel(firstPlace + 1, enoughFrames);
    CHECK_EQUAL(stations.box.wanted.station, 1U);
    Stations::turnWheel(firstPlace + 2, 5);
    stations.run();
    test::frames(longTime);
    stations.run();
    CHECK_EQUAL(stations.box.wanted.station, 2U);
    CHECK(stations.isPlaying("Beat"));
    CHECK_EQUAL(myMusicStation, "Techno");

    /* Both before the loader has read anything. */
    Stations::turnWheel(firstPlace + 1, enoughFrames);
    Stations::turnWheel(firstPlace, enoughFrames);
    CHECK_EQUAL(stations.song(), "");
    stations.run();
    test::frames(longTime);
    CHECK(stations.isPlaying("One"));
    CHECK_EQUAL(tuned.size(), 1U);
    isWheelHeld = false;
    stations.turnOff();
}

TEST(followsQuickStepsOverTheEndOfTheRadioWheel) {
    test::start();
    const Stations stations(threeFolders);
    stations.open();
    CHECK(rows::choose("My music on the radio"));
    stations.run();

    Stations::turnWheel(firstPlace + 2, enoughFrames);
    Stations::turnWheel(rockPlace, 5);
    Stations::turnWheel(firstPlace + 2, 5);
    stations.run();
    test::frames(longTime);
    CHECK(stations.isPlaying("Beat"));

    Stations::turnWheel(firstPlace, enoughFrames);
    Stations::turnWheel(rockPlace, enoughFrames);
    stations.run();
    test::frames(longTime);
    CHECK(stations.isPlaying("One"));
    Stations::turnWheel(firstPlace + 2, enoughFrames);
    stations.run();
    CHECK(stations.isPlaying("Beat"));
    CHECK_EQUAL(tuned.size(), 1U);
    isWheelHeld = false;
    stations.turnOff();
}

TEST(theWheelWinsOverTheMenu) {
    test::start();
    const Stations stations(threeFolders);
    stations.open();
    isWheelHeld = true;
    CHECK(rows::choose("My music on the radio"));
    Stations::turnWheel(firstPlace + 2, longTime);
    stations.run();
    CHECK(stations.isPlaying("Beat"));

    /* The radio stays where it is, and so does the music. */
    CHECK(rows::select("Station"));
    test::press(buttons::padLeft);
    stations.run();
    CHECK_EQUAL(tuned.back(), carriers[1]);
    test::frames(longTime);
    CHECK_EQUAL(test::game.message, "The radio did not change to your music.");
    stations.run();
    CHECK(stations.isPlaying("Beat"));
    isWheelHeld = false;
    stations.turnOff();
}

TEST(turnsOffWhenTheRadioNeverPlaysMyMusic) {
    test::start();
    const Stations stations(threeFolders);
    stations.open();
    isWheelHeld = true;
    CHECK(rows::choose("My music on the radio"));
    test::frames(longTime);
    CHECK_EQUAL(test::game.message, "On foot this works once a radio has played in a vehicle.");
    CHECK(stations.radio.hasItsOwnTiles());
}

TEST(remembersMyStationByItsName) {
    test::start("my_music_station=Techno\n");
    const Stations stations(threeFolders);
    stations.open();
    CHECK_EQUAL(stations.box.wanted.station, 2U);
    CHECK_EQUAL(stations.song(), "");
    CHECK(rows::choose("My music on the radio"));
    stations.run();
    CHECK_EQUAL(tuned.back(), carriers[2]);
    CHECK_EQUAL(stations.song(), "Beat");
    stations.turnOff();

    /* The first one plays while it is gone, but it stays the chosen one. */
    test::start("my_music_station=Polka\n");
    const Stations others(threeFolders);
    others.open();
    CHECK_EQUAL(others.box.wanted.station, 0U);
    CHECK_EQUAL(myMusicStation, "Polka");
}

TEST(showsMyStationsWithTheirPictures) {
    test::start();
    const Stations stations(threeFolders);
    stations.open();
    CHECK(rows::choose("Choose a station"));
    CHECK(test::shows(">My music<"));
    PictureFacts facts;
    myStationsPage.facts(facts, *selectedItem());
    CHECK_EQUAL(facts.caption, "2 songs");
    CHECK(rows::select("Jazz"));
    facts = {};
    myStationsPage.facts(facts, *selectedItem());
    CHECK_EQUAL(facts.caption, "1 song");
    CHECK_EQUAL(selectedItem()->label(), "Jazz");
    CHECK(rows::choose("Jazz"));
    stations.run();
    CHECK_EQUAL(tuned.back(), carriers[1]);
    CHECK_EQUAL(stations.song(), "Blue");
    CHECK_EQUAL(myMusicStation, "Jazz");
    test::press(buttons::circle);
    stations.turnOff();
}

TEST(keepsPlayingWhenAStationGetsAnotherPlace) {
    test::start();
    Stations stations(threeFolders);
    stations.open();
    CHECK(rows::choose("Choose a station"));
    CHECK(rows::choose("Techno"));
    stations.run();
    const uint32_t song = stations.box.wanted.song;

    stations.folders.erase(stations.folders.begin() + 1);
    test::press(buttons::circle);
    CHECK(rows::choose("Look for new songs"));
    stations.run();
    CHECK_EQUAL(stations.box.wanted.station, 1U);
    CHECK_EQUAL(stations.box.wanted.song, song);
    CHECK_EQUAL(tuned.back(), carriers[1]);
    CHECK_EQUAL(gameText(carriers[1]), "Techno");
    CHECK(stations.radio.isHidden(3));
    stations.turnOff();
}

TEST(playsAnotherStationWhenOneIsGone) {
    test::start();
    Stations stations(threeFolders);
    stations.open();
    CHECK(rows::choose("Choose a station"));
    CHECK(rows::choose("Techno"));
    stations.run();
    test::press(buttons::circle);

    stations.folders.pop_back();
    CHECK(rows::choose("Look for new songs"));
    stations.run();
    stations.run();
    CHECK_EQUAL(tuned.back(), carriers[0]);
    CHECK_EQUAL(stations.song(), "One");

    stations.folders.clear();
    CHECK(rows::choose("Look for new songs"));
    stations.run();
    CHECK_EQUAL(test::game.message, "Your songs are not in the folder any more.");
    CHECK_EQUAL(stations.song(), "");
    CHECK(stations.radio.hasItsOwnTiles());
    CHECK(rows::choose("Choose a station"));
    CHECK(test::shows("No stations"));
}

TEST(leavesTheRadioWheelForAnotherBuild) {
    test::start();
    const Stations stations(threeFolders);
    stations.open();
    CHECK(rows::choose("My music on the radio"));
    stations.run();
    CHECK(!radioFeature.stop());
    stations.run();
    CHECK(radioFeature.stop());
    CHECK(stations.radio.hasItsOwnTiles());
    CHECK(gameText(carriers[1]) == nullptr);
    CHECK_EQUAL(tuned.back(), textKeyOf("Rock FM"));
}

TEST(theRadioPageLeavesMyStationsOut) {
    test::start();
    const Stations stations(threeFolders);
    stations.open();
    CHECK(rows::choose("My music on the radio"));
    stations.run();
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(rows::choose("Radio & my music"));
    CHECK_EQUAL(::stations().size(), 1);
    CHECK(rows::choose("My music"));
    stations.turnOff();
}
