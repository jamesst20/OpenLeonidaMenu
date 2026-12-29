#include "check.hpp"
#include "fake_car.hpp"
#include "fake_radio.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/sound_volume.hpp"
#include "misc/radio_abi.hpp"
#include "misc/radio_songs.hpp"
#include "ol/ol.hpp"

#include <string>
#include <vector>

using namespace ol;

namespace {

using PedVehicle = test::Recorded<natives::pedVehicle>;
using Station = test::Recorded<menu::natives::radioStation>;
using Track = test::Recorded<menu::natives::radioTrack>;
using Hold = test::Recorded<menu::natives::radioHold>;
using Release = test::Recorded<menu::natives::radioRelease>;
using Title = test::Recorded<menu::natives::radioSongTitle>;
using Artist = test::Recorded<menu::natives::radioSongArtist>;
using Time = test::Recorded<menu::natives::radioSongTime>;
using Length = test::Recorded<menu::natives::radioSongLength>;
using Left = test::Recorded<menu::natives::radioSongLeft>;
using Skip = test::Recorded<menu::natives::radioSkip>;
using HeadphonesOn = test::Recorded<menu::natives::radioHeadphonesOn>;

/* What the game reads of a request. */
struct Asked {
    uint32_t priority;
    uint32_t station;
    uint32_t power;
    bool inVehicle;
};

std::vector<Asked> asked;
uint64_t answer;

Asked readRequest(uintptr_t request, bool inVehicle) {
    const auto word = [&](uintptr_t place) { return memory::read<uint32_t>(request + 8 + place); };
    CHECK_EQUAL(word(0x24), 0x01000001U);
    CHECK_EQUAL(word(0x14), word(0x18));
    return {.priority = word(0), .station = word(4), .power = word(0x14), .inVehicle = inVehicle};
}

template <bool inVehicle> void record(NativeContext *context) {
    asked.push_back(readRequest(context->args[0].u, inVehicle));
    context->result[0].u = answer;
}

/* The radio of one other vehicle, which comes after its handle. */
void recordOther(NativeContext *context) {
    asked.push_back(readRequest(context->args[2].u, true));
}

constexpr const char *rock = "Rock FM";
constexpr const char *jazz = "Jazz FM";

struct Played {
    uintptr_t station;
    uint32_t track;
    uint32_t list;
};

std::vector<Played> played;
int32_t inventoryLockDepth;
alignas(8) uint8_t stream[0x400];

void play(uintptr_t station, const menu::detail::SongRequest *request, bool /*always*/) {
    CHECK_EQUAL(inventoryLockDepth, 1);
    played.push_back({.station = station, .track = request->track, .list = request->list});
    stream[0x3aa] = 1;
}

/* Two stations and a locked one, of which the first is on. */
struct RadioPage {
    FakeRadio radio;

    RadioPage() {
        inventoryLockDepth = 0;
        test::put(addresses::inventoryLock, &inventoryLockDepth);
        test::put(
            addresses::lockEnter, +[](uintptr_t lock) {
                CHECK(lock == reinterpret_cast<uintptr_t>(&inventoryLockDepth));
                inventoryLockDepth++;
            });
        test::put(
            addresses::lockLeave, +[](uintptr_t lock) {
                CHECK(lock == reinterpret_cast<uintptr_t>(&inventoryLockDepth));
                CHECK(inventoryLockDepth > 0);
                inventoryLockDepth--;
            });
        radio.addStation(rock);
        radio.addStation(jazz);
        radio.addStation("The Vault", FakeRadio::Kind::Locked);
        test::put(menu::addresses::radioPlay, play);
        test::put(menu::addresses::radioStream, +[](uintptr_t) { return reinterpret_cast<uintptr_t>(stream); });
        asked.clear();
        played.clear();
        answer = 1;
        PedVehicle::use();
        Station::use();
        Track::use();
        Hold::use();
        Release::use();
        test::put(menu::natives::radioRequest, record<true>);
        test::put(menu::natives::headphonesRequest, record<false>);
        test::putRest(needs<radioNeeds, songNeeds>);
    }

    static void open() {
        test::openMenu();
        CHECK(rows::choose("Screen & sound"));
        CHECK(rows::choose("Radio & my music"));
    }
};

uint64_t bitsOf(float value) {
    return __builtin_bit_cast(uint32_t, value);
}

} // namespace

TEST(tunesTheHeadphonesOnFoot) {
    test::start();
    const RadioPage page;
    Station::result = 1;
    RadioPage::open();
    CHECK(test::shows(jazz));
    CHECK(rows::choose("Station"));
    CHECK_EQUAL(asked.size(), 1U);
    CHECK_EQUAL(asked[0].station, textKeyOf(jazz));
    CHECK_EQUAL(asked[0].priority, 4U);
    CHECK_EQUAL(asked[0].power, 1U);
    CHECK(!asked[0].inVehicle);
}

TEST(goesThroughTheStationsInAVehicle) {
    test::start();
    const RadioPage page;
    RadioPage::open();
    FakeCar::use({}, {});
    CHECK(rows::choose("Previous station"));
    CHECK_EQUAL(asked.back().station, textKeyOf(jazz));
    CHECK(asked.back().inVehicle);
    Station::result = 1;
    CHECK(rows::choose("Next station"));
    CHECK_EQUAL(asked.back().station, textKeyOf(rock));
    CHECK(rows::choose("Radio off"));
    CHECK_EQUAL(asked.back().station, 0U);
    CHECK_EQUAL(asked.back().power, 2U);
}

TEST(saysWhenThereIsNoRadio) {
    test::start();
    const RadioPage page;
    RadioPage::open();
    answer = 0;
    CHECK(rows::choose("Radio off"));
    CHECK_EQUAL(test::game.message, "There is no radio to use now.");
}

TEST(showsWhatIsPlaying) {
    test::start();
    RadioPage page;
    page.radio.addSongText(1001, "Can't Stop", "The Band");
    Title::use();
    Artist::use();
    Time::use();
    Length::use();
    Title::result = textKeyOf("1001S");
    Artist::result = textKeyOf("1001A");
    Time::result = bitsOf(65.0F);
    Length::result = bitsOf(200.0F);
    RadioPage::open();
    CHECK(test::shows("Can't Stop"));
    CHECK(test::shows("The Band"));
    CHECK(test::shows("1:05 / 3:20"));
    CHECK_EQUAL(Time::args[0].u, textKeyOf(rock));
    Title::result = 0;
    test::frame();
    CHECK(!test::shows("Can't Stop"));
}

TEST(skipsTheSong) {
    test::start();
    const RadioPage page;
    Left::use();
    Skip::use();
    Left::result = bitsOf(12.5F);
    Skip::result = 1;
    RadioPage::open();
    CHECK(rows::choose("Next song"));
    CHECK_EQUAL(Skip::args[0].u, textKeyOf(rock));
    CHECK_EQUAL(Skip::args[1].f, 12.5F);
    Station::result = 255;
    CHECK(rows::choose("Next song"));
    CHECK_EQUAL(Skip::count, 1);
    CHECK_EQUAL(test::game.message, "No radio is on.");
}

TEST(listsTheSongsOfAStation) {
    test::start();
    RadioPage page;
    page.radio.addSongText(1001, "Déjà Vu (Live)", "The Band");
    page.radio.addSongText(1002, "Deja Voodoo", "Somebody Else");
    page.radio.addSong(0, "", "");
    page.radio.addSong(0, "DEJA_VU", "THEBAND");
    page.radio.addSong(0, "DREAM_WEAVER", "GARY");
    page.radio.addSong(1, "OTHER", "NOBODY");
    RadioPage::open();
    CHECK(rows::choose("Songs of this station"));
    CHECK(test::shows("Déjà Vu (Live) - The Band"));
    CHECK(test::shows("Dream Weaver - Gary"));
    CHECK(!test::shows("Other - Nobody"));
}

TEST(playsASongAndLetsTheStationGoOn) {
    test::start();
    RadioPage page;
    const uint32_t song = page.radio.addSong(1, "OTHER", "NOBODY");
    RadioPage::open();
    CHECK(rows::choose("Songs of all stations"));
    CHECK(rows::choose("N"));
    CHECK(rows::choose("Nobody - Other"));
    CHECK_EQUAL(asked.back().station, textKeyOf(jazz));
    test::frames(5);
    CHECK_EQUAL(Hold::count, 0); /* the other station is still on */

    Station::result = 1;
    test::frames(3);
    CHECK_EQUAL(Hold::count, 1);
    CHECK_EQUAL(played.size(), 1U);
    CHECK_EQUAL(played[0].station, page.radio.station(1));
    CHECK_EQUAL(played[0].track, song);
    CHECK_EQUAL(played[0].list, FakeRadio::songList);
    CHECK_EQUAL(Release::count, 0);

    Track::result = song + 1;
    test::frames(2);
    CHECK_EQUAL(Release::count, 1);
    CHECK_EQUAL(Release::args[0].u, textKeyOf(jazz));
    CHECK_EQUAL(stream[0x3aa], 0);
    CHECK_EQUAL(inventoryLockDepth, 0);
}

TEST(neverLeavesAStationHeld) {
    test::start();
    RadioPage page;
    page.radio.addSong(0, "OTHER", "NOBODY");
    RadioPage::open();
    CHECK(rows::choose("Songs of this station"));
    CHECK(rows::choose("Other - Nobody"));
    test::frames(130);
    CHECK_EQUAL(Hold::count, 1);
    CHECK_EQUAL(Release::count, 1);
    CHECK_EQUAL(test::game.message, "This song cannot play now.");
    test::frames(130);
    CHECK_EQUAL(Release::count, 1);
    CHECK_EQUAL(inventoryLockDepth, 0);
}

TEST(goesOnWithTheStationOnFoot) {
    test::start();
    const RadioPage page;
    HeadphonesOn::use();
    RadioPage::open();
    Station::result = 1;
    test::frame();
    Station::result = 255;
    CHECK(rows::choose("Radio on foot"));
    test::frames(31);
    CHECK(!asked.empty());
    CHECK_EQUAL(asked.back().station, textKeyOf(jazz));
    CHECK(!asked.back().inVehicle);
    HeadphonesOn::result = 1;
    asked.clear();
    test::frames(61);
    CHECK(asked.empty());
    CHECK(rows::choose("Radio on foot"));
    test::frame();
    CHECK_EQUAL(asked.size(), 1U);
    CHECK_EQUAL(asked[0].power, 2U);
}

TEST(tunesEachVehicleOnce) {
    test::start();
    const RadioPage page;
    test::put(menu::natives::radioRequestFor, recordOther);
    using Cars = test::FakeEntities<2>;
    Cars::use(EntityKind::Vehicle);
    Cars::set(0, 0x20, 1);
    Cars::set(1, 0x20, 1);
    RadioPage::open();
    CHECK(rows::select("Station in every vehicle"));
    while (frameNumber() % 30 != 1) { /* just after a look for vehicles, so that none comes during the presses */
        test::frame();
    }
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    asked.clear();
    test::frames(70);
    CHECK_EQUAL(asked.size(), 2U);
    CHECK_EQUAL(asked[0].station, textKeyOf(jazz));
    CHECK_EQUAL(asked[0].power, 0U); /* a radio that is off stays off */

    asked.clear();
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    test::frames(70);
    CHECK_EQUAL(asked.size(), 4U); /* both at once for each of the two choices, and then no more */
}

TEST(tunesTheVehicleOfThePlayerOnce) {
    test::start();
    const RadioPage page;
    test::put(menu::natives::radioRequestFor, +[](NativeContext * /*context*/) {});
    RadioPage::open();
    FakeCar::use({}, {});
    CHECK(rows::select("Station in every vehicle"));
    constexpr int32_t noStation = 255;
    Station::result = noStation;
    asked.clear();
    test::press(buttons::padRight);
    test::frames(40);
    CHECK(asked.empty()); /* its radio is not on yet */
    Station::result = 0;
    test::frames(70);
    CHECK_EQUAL(asked.size(), 1U);
    CHECK_EQUAL(asked.back().station, textKeyOf(rock));
    CHECK(asked.back().inVehicle);

    test::press(buttons::padRight);
    CHECK_EQUAL(asked.size(), 2U);
    CHECK_EQUAL(asked.back().station, textKeyOf(jazz));
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
}

TEST(turnsTheRadioDown) {
    static menu::detail::SoundControl control;
    static int removed;
    static int manager;
    static void *pointer = &manager;
    removed = 0;
    control = {
        .unknown1 = {1.0F, 1.0F}, .volume = 1.0F, .volumeBefore = 1.0F, .target = 1.0F, .unknown2 = 1.0F, .time = 1.0F};
    test::start();
    const RadioPage page;
    test::put(menu::addresses::soundCategories, &pointer);
    test::put(
        menu::addresses::soundControlAdd, +[](uintptr_t, uint32_t kind) {
            CHECK_EQUAL(kind, 0x7cbec0fU);
            return &control;
        });
    test::put(menu::addresses::soundControlRemove, +[](uintptr_t, menu::detail::SoundControl *) { removed++; });
    RadioPage::open();
    CHECK(rows::select("Radio volume"));
    test::press(buttons::padLeft);
    test::frame();
    CHECK(control.volume > 0.94F && control.volume < 0.96F);
    CHECK_EQUAL(control.volume, control.target);
    CHECK_EQUAL(control.time, 0.0F);
    CHECK_EQUAL(removed, 0);
    test::press(buttons::padRight);
    test::frame();
    CHECK_EQUAL(removed, 1);
}
