#include "radio/song_list.hpp"

using namespace ol;

namespace {

/* --- What the game knows about its sounds ---------------------------------------------------- */

/* The kinds of data, by their first byte. */
enum class SoundData : uint8_t { Artist = 7, Name = 12, Track = 15, TrackList = 17 };

/* The game keeps its data in stores. A link says which store has a table with the place of the data. */
uintptr_t blockOf(uint32_t store, uint32_t block) {
    constexpr uint32_t stores = 10;
    constexpr uintptr_t blocksAt = 0x58;
    constexpr uintptr_t blockCountAt = 0x60;
    constexpr uintptr_t blockSize = 0xf8;
    constexpr uintptr_t isLoadedAt = 0xf1;
    if (store >= stores) {
        return 0;
    }
    const uintptr_t data = memory::readPointer(menu::addresses::modelData.get() + (store * sizeof(uintptr_t)));
    if (data == 0 || block >= memory::read<uint16_t>(data + blockCountAt)) {
        return 0;
    }
    const uintptr_t place = memory::readPointer(data + blocksAt) + (block * blockSize);
    return memory::read<uint8_t>(place + isLoadedAt) == 1 ? place : 0;
}

/* The data that a link leads to, or 0 when it is not loaded. */
uintptr_t dataOf(uint32_t link) {
    constexpr uint32_t firstSpecial = 0xfffffffd;
    constexpr uint32_t otherForm = 1U << 19U;
    constexpr uintptr_t tableAt = 0x94;
    constexpr uintptr_t bytesAt = 0x10;
    struct Table {
        uint32_t size;
        uintptr_t entries;
    } __attribute__((packed));
    struct Entry {
        uint32_t name;
        uint32_t place;
        uint16_t store;
    } __attribute__((packed));
    struct Bytes {
        uintptr_t first;
        uint32_t size;
    };

    if (link >= firstSpecial || (link & otherForm) != 0) {
        return 0;
    }
    const uintptr_t from = blockOf((link >> 20U) & 0xfU, link >> 24U);
    const auto table = from ? memory::read<Table>(from + tableAt) : Table{};
    const uint32_t index = link & (otherForm - 1);
    if (index >= table.size) {
        return 0;
    }
    const auto entry = memory::read<Entry>(table.entries + (index * sizeof(Entry)));
    if (entry.place >= firstSpecial) {
        return 0;
    }
    const uintptr_t block = blockOf(entry.store, entry.place >> 24U);
    const auto bytes = block ? memory::read<Bytes>(block + bytesAt) : Bytes{};
    const uint32_t offset = entry.place & 0xffffffU;
    return offset < bytes.size ? bytes.first + offset : 0;
}

/* The same, or 0 when it is of another kind. */
uintptr_t dataOf(uint32_t link, SoundData kind) {
    const uintptr_t data = dataOf(link);
    return data != 0 && memory::read<SoundData>(data) == kind ? data : 0;
}

struct TrackData {
    uint8_t unknown[8];
    uint32_t id;
    uint32_t sound;
    uint32_t name;
};

static_assert(offsetof(TrackData, name) == 0x10, "it must match the game");

/* The names of a song and of who made it, in capitals and without spaces. */
class NameData {
  public:
    explicit NameData(uint32_t link) : data_(dataOf(link, SoundData::Name)) {}

    [[nodiscard]] const char *title() const { return textAt(data_ + titleAt); }
    [[nodiscard]] int32_t artists() const {
        return data_ != 0 ? clamp<int32_t>(memory::read<uint8_t>(data_ + artistCountAt), 0, mostArtists) : 0;
    }
    [[nodiscard]] const char *artist(int32_t index) const {
        const uintptr_t link = data_ + artistsAt + (static_cast<uintptr_t>(index) * artistSize);
        const uintptr_t artist = dataOf(memory::read<uint32_t>(link), SoundData::Artist);
        return artist != 0 ? textAt(artist + artistNameAt) : "";
    }

    static constexpr int32_t mostArtists = 6;

  private:
    static constexpr uintptr_t titleAt = 0xc;
    static constexpr uintptr_t artistCountAt = 0x60;
    static constexpr uintptr_t artistsAt = 0x64;
    static constexpr uintptr_t artistSize = 8;
    static constexpr uintptr_t artistNameAt = 5;

    [[nodiscard]] const char *textAt(uintptr_t place) const {
        constexpr size_t mostLetters = 64;
        return data_ != 0 && memory::isReadable(place, mostLetters) ? reinterpret_cast<const char *>(place) : "";
    }

    uintptr_t data_;
};

/* --- The lists of a station ------------------------------------------------------------------ */

/* Calls `visit` for each track of a station: the songs, and also what is between them. */
template <typename Visit> void eachTrack(StationId station, const Visit &visit) {
    constexpr uint32_t mostBuckets = 256;
    constexpr uint32_t mostLists = 64;
    constexpr uint32_t mostTracks = 512;
    constexpr uintptr_t kindAt = 8;
    constexpr uintptr_t arrayAt = 0x44;
    constexpr uintptr_t ownTracksAt = 0x48;
    struct Buckets {
        uintptr_t first;
        uint32_t size;
    };
    struct Node {
        uint64_t key;
        uintptr_t lists;
        uintptr_t next;
    };
    struct Lists {
        uint32_t unknown;
        uint32_t size;
        uintptr_t first; /* 16 bytes for each, which begin with a pointer */
    };

    const auto visitList = [&visit](uintptr_t list) {
        if (list == 0 || memory::read<SoundData>(list) != SoundData::TrackList) {
            return;
        }
        const auto kind = memory::read<uint32_t>(list + kindAt);
        const uintptr_t array = dataOf(memory::read<uint32_t>(list + arrayAt));
        const uint32_t size = array ? memory::read<uint32_t>(array + 8) : memory::read<uint16_t>(list + ownTracksAt);
        const uintptr_t first = array ? array + 0xc : list + ownTracksAt + 4;
        for (uint32_t i = 0; i < size && i < mostTracks; i++) {
            visit(memory::read<uint32_t>(first + (i * sizeof(uint32_t))), kind);
        }
    };

    const uintptr_t data = stationData(station);
    const auto buckets = data ? memory::read<Buckets>(data + menu::values::stationLists.get()) : Buckets{};
    for (uint32_t i = 0; i < buckets.size && i < mostBuckets; i++) {
        uintptr_t place = memory::readPointer(buckets.first + (i * sizeof(uintptr_t)));
        for (uint32_t k = 0; place != 0 && k < mostBuckets; k++) {
            const auto node = memory::read<Node>(place);
            const auto lists = node.lists ? memory::read<Lists>(node.lists) : Lists{};
            for (uint32_t n = 0; n < lists.size && n < mostLists; n++) {
                visitList(memory::readPointer(lists.first + (n * 16U)));
            }
            place = node.next;
        }
    }
}

/* --- Finding the texts of a song ------------------------------------------------------------- */

/* The letters and digits of a name, so that "Can't Stop" and "CANT_STOP" are the same. */
class PlainName {
  public:
    PlainName() = default;
    explicit PlainName(const char *text) {
        for (; text && *text != '\0' && length_ < most; text++) {
            const char letter = plain(text);
            if (letter != '\0') {
                text_[length_++] = letter;
            }
        }
    }

    [[nodiscard]] bool isEmpty() const { return length_ == 0; }
    [[nodiscard]] int32_t length() const { return length_; }
    friend bool operator==(const PlainName &a, const PlainName &b) {
        return a.length_ == b.length_ && a.sharedWith(b) == a.length_;
    }

    /* How many letters are the same at the start. */
    [[nodiscard]] int32_t sharedWith(const PlainName &other) const {
        int32_t same = 0;
        while (same < length_ && same < other.length_ && text_[same] == other.text_[same]) {
            same++;
        }
        return same;
    }

    [[nodiscard]] bool isIn(const PlainName &other) const {
        for (int32_t start = 0; start + length_ <= other.length_; start++) {
            if (sameBytes(other.text_ + start, text_, static_cast<size_t>(length_))) {
                return true;
            }
        }
        return false;
    }

  private:
    static constexpr int32_t most = 60;

    /* The letter without its accent, or 0 for what is no letter. Steps over the first byte of an accented one. */
    static char plain(const char *&text) {
        constexpr uint8_t accented = 0xc3; /* starts the letters from 0xc0 to 0xff in UTF-8 */
        constexpr char letters[] = "aaaaaa\0ceeeeiiii\0nooooo\0\0uuuuy\0\0"
                                   "aaaaaa\0ceeeeiiii\0nooooo\0\0uuuuy\0y";
        const char letter = *text;
        if (static_cast<uint8_t>(letter) == accented && text[1] != '\0') {
            text++;
            return letters[static_cast<uint8_t>(*text) & 0x3fU];
        }
        if (letter >= 'A' && letter <= 'Z') {
            return static_cast<char>(letter - 'A' + 'a');
        }
        const bool isPlain = (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9');
        return isPlain ? letter : '\0';
    }

    char text_[most] = {};
    int32_t length_ = 0;
};

enum class SongText : char { Title = 'S', Artist = 'A' };

uint32_t keyOf(uint32_t number, SongText text) {
    char name[16];
    TextWriter(name).append(number, static_cast<char>(text));
    return textKeyOf(name);
}

constexpr uint32_t firstNumber = 1001;

/* The numbers that have texts. The game has no list of them, but they stay the same while it runs. */
List<const uint16_t> songNumbers(const TextFile &texts) {
    constexpr uint32_t lastNumber = 15999;
    static FixedList<uint16_t, 1024> numbers;
    if (numbers.isEmpty() && texts) {
        for (uint32_t number = firstNumber; number <= lastNumber; number++) {
            if (texts.text(keyOf(number, SongText::Title))) {
                numbers.add(static_cast<uint16_t>(number));
            }
        }
    }
    return numbers;
}

/* Looks for the texts of the songs of one station. The game links them only while a song plays, so this goes by how
 * they are spelled. */
class TextSearch {
  public:
    void start() { count_ = 0; }

    void add(Song &song) {
        Wanted &wanted = wanted_[count_++];
        const NameData names(song.name);
        wanted = {.song = &song, .title = PlainName(names.title()), .artistCount = names.artists()};
        for (int32_t i = 0; i < wanted.artistCount; i++) {
            wanted.artists[i] = PlainName(names.artist(i));
        }
    }

    void compare(uint16_t number, const char *title, const char *artist) {
        const PlainName plainTitle(title);
        const PlainName plainArtist(artist);
        for (int32_t i = 0; i < count_ && !plainTitle.isEmpty(); i++) {
            const int32_t score = wanted_[i].compare(plainTitle, plainArtist);
            if (score > wanted_[i].best) {
                wanted_[i].best = score;
                wanted_[i].song->number = number;
            }
        }
    }

  private:
    struct Wanted {
        Song *song = nullptr;
        PlainName title;
        PlainName artists[NameData::mostArtists] = {};
        int32_t artistCount = 0;
        int32_t best = 0;

        /* 0 when it is another song. */
        [[nodiscard]] int32_t compare(const PlainName &otherTitle, const PlainName &otherArtist) const {
            constexpr int32_t sameTitle = 100;
            constexpr int32_t sameSong = 200;
            constexpr int32_t fewestLetters = 4;
            const bool isArtist = isBy(otherArtist);
            if (title.isEmpty()) {
                return 0;
            }
            if (title == otherTitle) {
                return isArtist ? sameSong : sameTitle;
            }
            const int32_t same = title.sharedWith(otherTitle);
            const bool isPart = title.isIn(otherTitle) || otherTitle.isIn(title);
            return isArtist && (same >= fewestLetters || isPart) ? same + 1 : 0;
        }

        [[nodiscard]] bool isBy(const PlainName &other) const {
            for (int32_t i = 0; i < artistCount && !other.isEmpty(); i++) {
                if (!artists[i].isEmpty() && (artists[i].isIn(other) || other.isIn(artists[i]))) {
                    return true;
                }
            }
            return false;
        }
    };

    Wanted wanted_[SongReader::mostInStation];
    int32_t count_ = 0;
};

/* "DREAM_WEAVER" becomes "Dream Weaver". */
void writeReadable(TextWriter &out, const char *name) {
    bool isFirst = true;
    for (; *name != '\0'; name++) {
        const bool isGap = *name == '_';
        const bool isCapital = *name >= 'A' && *name <= 'Z';
        const bool isSmall = *name >= 'a' && *name <= 'z';
        char letter = isGap ? ' ' : *name;
        if (isCapital && !isFirst) {
            letter = static_cast<char>(letter - 'A' + 'a');
        } else if (isSmall && isFirst) {
            letter = static_cast<char>(letter - 'a' + 'A');
        }
        out.append(letter);
        isFirst = isGap;
    }
}

/* Whether a song is there twice, such as with other words for the day. */
bool hasEarlier(const List<const Song> &songs, int32_t index) {
    for (int32_t i = 0; i < index; i++) {
        if (songs[index].number != 0 && songs[i].number == songs[index].number) {
            return true;
        }
    }
    return false;
}

} // namespace

SongReader::SongReader() : texts_(TextFile::with(keyOf(firstNumber, SongText::Title))) {}

List<const Song> SongReader::read(int32_t station) {
    static FixedList<Song, mostInStation> songs;
    static TextSearch search;
    songs.clear();
    search.start();
    if (!stations().contains(station)) {
        return songs;
    }
    eachTrack(stations()[station], [station](uint32_t track, uint32_t list) {
        const uintptr_t data = dataOf(track, SoundData::Track);
        const auto read = data ? memory::read<TrackData>(data) : TrackData{};
        const char *const title = data ? NameData(read.name).title() : "";
        bool isNew = title[0] != '\0' && !songs.isFull();
        for (const Song &other : songs) {
            isNew = isNew && other.name != read.name;
        }
        if (isNew) {
            songs.add({
                .track = track,
                .trackId = read.id,
                .list = list,
                .name = read.name,
                .station = static_cast<uint8_t>(station),
            });
            search.add(songs[songs.size() - 1]);
        }
    });
    for (const uint16_t number : songNumbers(texts_)) {
        search.compare(number, texts_.text(keyOf(number, SongText::Title)),
                       texts_.text(keyOf(number, SongText::Artist)));
    }
    for (int32_t i = songs.size() - 1; i > 0; i--) {
        if (hasEarlier(songs, i)) {
            songs.remove(i);
        }
    }
    return songs;
}

void SongReader::writeTitle(TextWriter &out, const Song &song) const {
    if (const char *const text = song.number != 0 ? texts_.text(keyOf(song.number, SongText::Title)) : nullptr) {
        out.append(text);
    } else {
        writeReadable(out, NameData(song.name).title());
    }
}

void SongReader::writeArtist(TextWriter &out, const Song &song) const {
    if (const char *const text = song.number != 0 ? texts_.text(keyOf(song.number, SongText::Artist)) : nullptr) {
        out.append(text);
        return;
    }
    const NameData names(song.name);
    for (int32_t i = 0; i < names.artists(); i++) {
        out.append(i > 0 ? ", " : "");
        writeReadable(out, names.artist(i));
    }
}
