#include "misc/radio.hpp"
#include "common/lowest_is.hpp"
#include "common/sound_volume.hpp"

#include "misc/misc.hpp"
#include "misc/my_music.hpp"
#include "misc/my_stations.hpp"
#include "misc/radio_options.hpp"
#include "misc/radio_songs.hpp"

using namespace ol;

namespace {

constexpr uintptr_t stationsAt = 0x40;
constexpr uintptr_t stationCountAt = 0x840;
constexpr uintptr_t wheelChangedAt = 0x978; /* a byte that makes the game read the stations again */
constexpr int32_t mostInGame = 255;

/* What the game says about a station. */
struct StationSettings {
    uint8_t kind;
    uint8_t flags[4]; /* two bits for each, of which 1 is yes */
    uint8_t unknown[3];
    StationId name;
    uint32_t order; /* on the radio wheel */

    /* The one for a place of its own and the one that a mission unlocks are not on the radio wheel. */
    [[nodiscard]] bool isOnTheWheel() const { return !isSet(1) && !isSet(2); }

  private:
    [[nodiscard]] bool isSet(uint32_t flag) const {
        return ((static_cast<uint32_t>(flags[0]) >> (flag * 2U)) & 3U) == 1;
    }
};

static_assert(offsetof(StationSettings, name) == 8, "it must match the game");

uintptr_t dataAt(int32_t place) {
    const uintptr_t all = memory::readPointer(menu::addresses::radioStations.get());
    const auto size = all ? memory::read<int32_t>(all + stationCountAt) : 0;
    const bool isIn = place >= 0 && place < size && place < mostInGame;
    return isIn ? memory::readPointer(all + stationsAt + (static_cast<uintptr_t>(place) * sizeof(uintptr_t))) : 0;
}

StationSettings settingsAt(int32_t place) {
    const uintptr_t data = dataAt(place);
    const uintptr_t settings = data ? memory::readPointer(data + menu::values::stationSettings.get()) : 0;
    return settings ? memory::read<StationSettings>(settings) : StationSettings{};
}

FixedList<StationId, mostStations> ids;
char nameTexts[mostStations][32];
const char *names[mostStations + 1] = {"-", nullptr};
const char *everyCarNames[mostStations + 2] = {"Off", nullptr};
int32_t stationChoice;

int32_t placeOf(StationId station) {
    for (int32_t i = 0; i < ids.size(); i++) {
        if (ids[i] == station) {
            return i;
        }
    }
    return -1;
}

void tune() {
    if (stations().contains(stationChoice)) {
        tuneRadio(ids[stationChoice]);
    }
}

/* From the one that is on, so that it also follows the radio wheel. */
void tuneBeside(int32_t step) {
    const int32_t size = ids.size();
    if (size > 0) {
        const int32_t now = placeOf(stationNow());
        stationChoice = ((now >= 0 ? now : stationChoice) + step + size) % size;
        tune();
    }
}

void switchOff() {
    using Power = RadioRequest::Power;
    radioOnFoot = false;
    if (!askRadio({.power = Power::Off, .sound = Power::Off})) {
        showProblem("There is no radio to use now.");
    }
}

/* --- What is playing ------------------------------------------------------------------------- */

/* A text about the song that is on. Looking one up goes through all texts of the game, so that is only done for
 * another song, and once in a while. */
template <NativeId find> void writeSong(TextWriter &out) {
    constexpr uint32_t framesBetweenLooks = 60;
    static uint32_t shown;
    static uint32_t lookedAt;
    static char text[64];
    const auto key = find.call<uint32_t>(radioOwner());
    if (key != shown || frameNumber() - lookedAt > framesBetweenLooks) {
        const char *const now = gameText(key);
        TextWriter(text).append(now ? now : "");
        shown = key;
        lookedAt = frameNumber();
    }
    out.append(key != 0 && text[0] != '\0' ? text : "-");
}

void writeMinutes(TextWriter &out, float time) {
    constexpr int32_t minute = 60;
    const auto seconds = static_cast<int32_t>(time);
    out.append(seconds / minute, seconds % minute < 10 ? ":0" : ":", seconds % minute);
}

void writeTime(TextWriter &out) {
    const StationId station = stationNow();
    const auto length = station != 0 ? menu::natives::radioSongLength.call<float>(station) : 0.0F;
    if (!(length > 0.0F)) {
        out.append("-");
        return;
    }
    writeMinutes(out, clamp(menu::natives::radioSongTime.call<float>(station), 0.0F, length));
    out.append(" / ");
    writeMinutes(out, length);
}

void readStations() {
    ids.clear();
    const TextFile texts = stationTexts();
    for (int32_t i = 0; i < mostInGame && !ids.isFull(); i++) {
        const StationSettings settings = settingsAt(i);
        const char *const name = settings.name != 0 ? texts.text(settings.name) : nullptr;
        if (name && settings.isOnTheWheel() && MyStations::placeOf(settings.name) < 0) {
            const int32_t place = ids.size();
            TextWriter(nameTexts[place]).append(name);
            names[place] = nameTexts[place];
            everyCarNames[place + 1] = nameTexts[place];
            ids.add(settings.name);
        }
    }
    if (ids.isEmpty()) {
        names[0] = "-";
    }
    names[ids.isEmpty() ? 1 : ids.size()] = nullptr;
    everyCarNames[ids.size() + 1] = nullptr;
    const int32_t now = placeOf(stationNow());
    stationChoice = clamp(now >= 0 ? now : stationChoice, 0, ids.isEmpty() ? 0 : ids.size() - 1);
}

constexpr const OffsetId *tuneNeeds = needs<radioNeeds>;

constexpr Item items[] = {
    Section("Now playing"),
    Choice("Station", stationChoice, Names::asTheyAre(names))
        .onChange(tune)
        .onConfirm(tune)
        .needs(tuneNeeds)
        .about("The station that plays now; left and right change it"),
    Info("Song", writeSong<menu::natives::radioSongTitle>).needs(needs<radioNeeds, menu::natives::radioSongTitle>),
    Info("Artist", writeSong<menu::natives::radioSongArtist>).needs(needs<radioNeeds, menu::natives::radioSongArtist>),
    Info("Time", writeTime).needs(needs<radioNeeds, menu::natives::radioSongTime, menu::natives::radioSongLength>),
    Action("Next song", skipSong).needs(needs<radioNeeds, skipNeeds>).about("Skips the rest of this one"),
    Action("Next station", [] { tuneBeside(1); }).needs(tuneNeeds),
    Action("Previous station", [] { tuneBeside(-1); }).needs(tuneNeeds),
    Action("Radio off", switchOff).needs(tuneNeeds).about("Also switches Radio on foot off"),
    Section("Songs"),
    Submenu("Songs of this station", stationSongsPage)
        .needs(needs<radioNeeds, songNeeds>)
        .about("Choose a song to play it now"),
    Submenu("Songs of all stations", allSongsPage)
        .needs(needs<radioNeeds, songNeeds>)
        .about("By the first letter of the artist; the radio changes to its station"),
    Submenu("My music", myMusicPage).needs(needs<myMusicNeeds>).about("Your own songs from a folder on the console"),
    Section("Options"),
    Toggle("Radio on foot", radioOnFoot).needs(needs<onFootNeeds>).about("The radio plays on when you get out"),
    Choice("Station in every vehicle", everyCarStation, everyCarNames)
        .onChange(changeEveryCar)
        .needs(needs<everyCarNeeds>)
        .about("All vehicles within 150 m play it; you can still change it"),
    Number("Radio volume", radioVolume, radioVolumeRange, "%")
        .shows(percentOfNormal)
        .needs(needs<SoundVolume::needs>)
        .about("How loud the radio is; 100% is normal"),
};

constexpr Setting settings[] = {
    {"radio_on_foot", radioOnFoot, false},
    {"radio_volume", radioVolume, radioVolumeRange},
    {"my_music_shuffle", myMusicShuffle, false},
    {"my_music_station", myMusicStation},
};

} // namespace

List<const StationId> stations() {
    return ids;
}

uintptr_t stationData(StationId station) {
    for (int32_t i = 0; station != 0 && i < mostInGame; i++) {
        if (settingsAt(i).name == station) {
            return dataAt(i);
        }
    }
    return 0;
}

bool setOnTheWheel(StationId station, bool isShown) {
    constexpr uintptr_t flagsAt = offsetof(StationSettings, flags);
    constexpr uint32_t hiddenFlag = 3U << 4U;
    constexpr uint8_t isHidden = 1U << 4U;
    const uintptr_t all = memory::readPointer(menu::addresses::radioStations.get());
    const uintptr_t data = stationData(station);
    const uintptr_t settings = data ? memory::readPointer(data + menu::values::stationSettings.get()) : 0;
    if (all == 0 || settings == 0) {
        return false;
    }
    const auto others = static_cast<uint8_t>(memory::read<uint8_t>(settings + flagsAt) & ~hiddenFlag);
    const auto flags = isShown ? others : static_cast<uint8_t>(others + isHidden);
    return memory::write<uint8_t>(settings + flagsAt, flags) && memory::write<uint8_t>(all + wheelChangedAt, 1);
}

uint32_t moveOnTheWheel(StationId station, uint32_t order) {
    constexpr uintptr_t orderAt = offsetof(StationSettings, order);
    const uintptr_t data = stationData(station);
    const uintptr_t settings = data ? memory::readPointer(data + menu::values::stationSettings.get()) : 0;
    const auto before = settings ? memory::read<uint32_t>(settings + orderAt) : 0;
    if (settings) {
        memory::write<uint32_t>(settings + orderAt, order);
    }
    return before;
}

TextFile stationTexts() {
    return TextFile::with(settingsAt(0).name);
}

uint16_t soundNumberOf(StationId station) {
    constexpr uintptr_t numberAt = 8;
    const uintptr_t data = stationData(station);
    return data != 0 ? memory::read<uint16_t>(data + numberAt) : 0;
}

StationId stationNow() {
    return settingsAt(menu::natives::radioStation.call<int32_t>()).name;
}

Entity radioOwner() {
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    return vehicle ? static_cast<Entity>(vehicle) : static_cast<Entity>(player);
}

bool askHeadphones(RadioRequest request) {
    return menu::natives::headphonesRequest.call<bool>(&request);
}

bool askRadio(RadioRequest request) {
    const bool isDriving = static_cast<bool>(Player::current().vehicle());
    return isDriving ? menu::natives::radioRequest.call<bool>(&request) : askHeadphones(request);
}

bool tuneRadio(StationId station) {
    const bool isDone = askRadio({.station = station});
    if (!isDone) {
        showProblem("There is no radio to use now.");
    }
    return isDone;
}

const Feature radioFeature = {
    .settings = settings,
    .background =
        [] {
            updateSongRequest();
            updateRadioVolume();
            updateMyMusic();
        },
    .frame =
        [] {
            updateRadioOnFoot();
            updateEveryCar();
        },
    .stop =
        [] {
            radioVolume = radioVolumeRange.initial; /* or the next build would turn it down once more */
            return stopMyMusic();
        },
};

const Page radioPage = {
    .title = "Radio & my music",
    .items = items,
    .opened = [](const Page & /*page*/) { readStations(); },
    .hasFixedRows = true,
};
