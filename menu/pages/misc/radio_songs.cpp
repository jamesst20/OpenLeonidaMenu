#include "misc/radio_songs.hpp"

#include "common/game_lock.hpp"
#include "common/natural_order.hpp"
#include "misc/song_list.hpp"

using namespace ol;

namespace {

/* --- Playing one ----------------------------------------------------------------------------- */

/* Puts a song on the station. The station is held for that moment, so that it does not start another one itself. */
class SongPlayer {
  public:
    void play(const Song &song) {
        stop();
        if (stations().contains(song.station) && tuneRadio(stations()[song.station])) {
            station_ = stations()[song.station];
            song_ = song;
            state_ = State::Tuning;
            began_ = frameNumber();
        }
    }

    void update() {
        if (state_ == State::Tuning && stationNow() == station_ && isRunning()) {
            menu::natives::radioHold.call(station_);
            start();
            state_ = State::Starting;
            began_ = frameNumber();
        } else if (state_ == State::Starting && menu::natives::radioTrack.call<uint32_t>(station_) == song_.trackId) {
            allowSkipping();
            stop();
        } else if (state_ != State::Nothing && frameNumber() - began_ > patience) {
            stop();
            showHelp("This song cannot play now.");
        }
    }

  private:
    enum class State : uint8_t { Nothing, Tuning, Starting };

    static constexpr uint32_t patience = 120; /* frames */

    /* What the game wants to know about a song to play. */
    struct Request {
        uint32_t kind = 0xaaaaaa12;
        uint32_t unknown1 = 0xaa;
        uint32_t track = 0;
        uint32_t otherTrack = 0xffffffff;
        uint32_t list = 0;
        float start = 0.0F;
        uint32_t unknown2[10] = {};
    };

    static_assert(offsetof(Request, list) == 0x10, "it must match the game");

    /* What the station plays right now, or 0 while nobody listens to it. */
    [[nodiscard]] uintptr_t stream() const {
        auto *const find = menu::addresses::radioStream.function<uintptr_t(uintptr_t)>();
        const uintptr_t data = stationData(station_);
        return data != 0 && find ? find(data) : 0;
    }

    [[nodiscard]] bool isRunning() const {
        const GameLock lock(addresses::inventoryLock.get());
        return stream() != 0;
    }

    void start() const {
        auto *const play = menu::addresses::radioPlay.function<void(uintptr_t, const Request *, bool)>();
        const GameLock lock(addresses::inventoryLock.get());
        const uintptr_t data = stationData(station_);
        if (data != 0 && play) {
            const Request request = {.track = song_.track, .list = song_.list};
            play(data, &request, false);
        }
    }

    /* The game does not skip a song that it was asked for. */
    void allowSkipping() const {
        const GameLock lock(addresses::inventoryLock.get());
        if (const uintptr_t now = stream()) {
            memory::write<uint8_t>(now + menu::values::streamKeepsTime.get(), 0);
        }
    }

    void stop() {
        if (state_ == State::Starting) {
            menu::natives::radioRelease.call(station_);
        }
        state_ = State::Nothing;
    }

    Song song_;
    StationId station_ = 0;
    uint32_t began_ = 0;
    State state_ = State::Nothing;
};

SongPlayer player;

/* --- The lists ------------------------------------------------------------------------------- */

/* The rows of the page with songs that is open, in the order of their names. */
class SongRows {
  public:
    void clear() { size_ = 0; }

    void add(const SongReader &reader, const Song &song, bool isTitleFirst) {
        if (size_ == most) {
            return;
        }
        Row row = {.song = song};
        TextWriter out(row.label);
        if (isTitleFirst) {
            reader.writeTitle(out, song);
            out.append(" - ");
            reader.writeArtist(out, song);
        } else {
            reader.writeArtist(out, song);
            out.append(" - ");
            reader.writeTitle(out, song);
        }
        endAtLetter(row.label);
        int32_t place = size_++;
        for (; place > 0 && comesBefore(row.label, rows_[place - 1].label); place--) {
            rows_[place] = rows_[place - 1];
        }
        rows_[place] = row;
    }

    [[nodiscard]] List<const Item> items() {
        static constexpr Item none[] = {
            Info("No songs", [](TextWriter &out) { out.append("known by the game"); }),
        };
        for (int32_t i = 0; i < size_; i++) {
            songRowItems[i] = Action(rows_[i].label, [](const Item &item) {
                                  player.play(item.context<Song>());
                              }).with(&rows_[i].song);
        }
        return size_ > 0 ? List<const Item>(songRowItems, size_) : List<const Item>(none);
    }

  private:
    static constexpr int32_t most = mostSongRows;

    struct Row {
        Song song;
        char label[64] = {};
    };

    /* A text that is cut off may end in the middle of an accented letter, which has several bytes. */
    static void endAtLetter(char *text) {
        const auto isFollowing = [](char byte) { return (static_cast<uint8_t>(byte) & 0xc0U) == 0x80; };
        const size_t length = textLength(text);
        size_t last = length;
        while (last > 0 && isFollowing(text[last - 1])) {
            last--;
        }
        if (last > 0 && length - last + 1 < bytesOf(static_cast<uint8_t>(text[last - 1]))) {
            text[last - 1] = '\0';
        }
    }

    /* How many bytes a letter has that starts with this one. */
    static size_t bytesOf(uint8_t first) {
        if (first >= 0xf0) {
            return 4;
        }
        if (first >= 0xe0) {
            return 3;
        }
        return first >= 0xc0 ? 2 : 1;
    }

    Row rows_[most];
    int32_t size_ = 0;
};

SongRows rows;

void openStation(const Page & /*page*/) {
    const StationId now = stationNow();
    SongReader reader;
    rows.clear();
    for (int32_t i = 0; i < stations().size(); i++) {
        if (stations()[i] == now) {
            for (const Song &song : reader.read(i)) {
                rows.add(reader, song, true);
            }
        }
    }
    stationSongsPage.items = rows.items();
}

/* --- All songs, by the first letter of the artist -------------------------------------------- */

constexpr const char *letters[] = {
    "0-9", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N",   "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
};

/* The place of a name in the letters. Others than A to Z are with the digits. */
int32_t letterOf(const char *name) {
    const char first = name[0] >= 'a' ? static_cast<char>(name[0] - 'a' + 'A') : name[0];
    return first >= 'A' && first <= 'Z' ? first - 'A' + 1 : 0;
}

struct LetterSong {
    Song song;
    int32_t letter;
};

FixedList<LetterSong, 1024> allSongs;
Page letterPages[count(letters)];

void readAllSongs() {
    SongReader reader;
    allSongs.clear();
    for (int32_t i = 0; i < stations().size(); i++) {
        for (const Song &song : reader.read(i)) {
            char artist[8];
            TextWriter out(artist);
            reader.writeArtist(out, song);
            allSongs.add({.song = song, .letter = letterOf(artist)});
        }
    }
}

void openLetter(const Page &page) {
    const auto letter = static_cast<int32_t>(&page - letterPages);
    const SongReader reader;
    rows.clear();
    for (const LetterSong &entry : allSongs) {
        if (entry.letter == letter) {
            rows.add(reader, entry.song, false);
        }
    }
    letterPages[letter].items = rows.items();
}

void openLetters(const Page & /*page*/) {
    static Item items[count(letters)];
    int32_t size = 0;
    readAllSongs();
    for (int32_t i = 0; i < count(letters); i++) {
        bool hasSongs = false;
        for (const LetterSong &entry : allSongs) {
            hasSongs = hasSongs || entry.letter == i;
        }
        letterPages[i] = {.title = letters[i], .opened = openLetter};
        if (hasSongs) {
            items[size++] = Submenu(letters[i], letterPages[i]);
        }
    }
    allSongsPage.items = {items, size};
}

} // namespace

Item songRowItems[mostSongRows];
Page stationSongsPage = {.title = "Songs of this station", .opened = openStation};
Page allSongsPage = {.title = "Songs of all stations", .opened = openLetters};

void skipSong() {
    const StationId station = stationNow();
    if (station == 0) {
        showHelp("No radio is on.");
        return;
    }
    if (!menu::natives::radioSkip.call<bool>(station, menu::natives::radioSongLeft.call<float>(station))) {
        showHelp("This song cannot be skipped now.");
    }
}

void updateSongRequest() {
    if (areKnown(needs<radioNeeds, songPlayNeeds>)) {
        player.update();
    }
}
