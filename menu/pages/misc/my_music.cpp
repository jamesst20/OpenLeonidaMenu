#include "misc/my_music.hpp"

#include "misc/my_stations.hpp"
#include "misc/radio_songs.hpp"

using namespace ol;

bool myMusicShuffle;
char myMusicStation[64];

namespace {

bool isPaused;

/* The songs in the order in which they play. */
class PlayOrder {
  public:
    /* The song that plays stays the one that plays. */
    void arrange(int32_t count, bool isMixed, int32_t playing) {
        size_ = clamp<int32_t>(count, 0, most);
        for (int32_t i = 0; i < size_; i++) {
            const int32_t other = isMixed ? randomBelow(i + 1) : i;
            songs_[i] = songs_[other];
            songs_[other] = static_cast<uint8_t>(i);
        }
        moveTo(playing);
    }

    void moveTo(int32_t song) {
        place_ = 0;
        for (int32_t i = 0; i < size_; i++) {
            if (int32_t{songs_[i]} == song) {
                place_ = i;
            }
        }
    }

    /* The song so many places further, or -1 without songs. */
    int32_t step(int32_t places) {
        if (size_ == 0) {
            return -1;
        }
        place_ = (place_ + places + size_) % size_;
        return songs_[place_];
    }

    [[nodiscard]] int32_t size() const { return size_; }

  private:
    static constexpr int32_t most = mostSongRows;

    uint8_t songs_[most] = {};
    int32_t size_ = 0;
    int32_t place_ = 0;
};

/* The title and the artist of the song that plays. The game shows them where it names the one that the station really
 * plays. */
class SongTexts {
  public:
    void set(int32_t song) {
        setFromFileName(Music::songName(song));
        if (!sameText(Music::songTitle(song), Music::songName(song))) {
            TextWriter(title_).append(Music::songTitle(song));
        }
        if (Music::songArtist(song)[0] != '\0') {
            TextWriter(artist_).append(Music::songArtist(song));
        }
    }

    void clear() {
        title_[0] = '\0';
        artist_[0] = '\0';
    }

    void update(bool areWanted) {
        const Entity owner = areWanted ? radioOwner() : Entity();
        const auto title = areWanted ? menu::natives::radioSongTitle.call<uint32_t>(owner) : 0;
        const auto artist = areWanted ? menu::natives::radioSongArtist.call<uint32_t>(owner) : 0;
        replace(shownTitle_, title, title_);
        replace(shownArtist_, artist, artist_);
    }

    [[nodiscard]] const char *title() const { return title_; }
    [[nodiscard]] const char *artist() const { return artist_; }

  private:
    /* Many files are called "Artist - Title". */
    void setFromFileName(const char *name) {
        const char *title = name;
        for (const char *rest = name; *rest != '\0'; rest++) {
            if (rest[0] == ' ' && rest[1] == '-' && rest[2] == ' ') {
                title = rest + 3;
                break;
            }
        }
        TextWriter(title_).append(title);
        TextWriter artist(artist_);
        for (const char *letter = name; letter + 3 < title; letter++) {
            artist.append(*letter);
        }
    }

    static void replace(TextReplacement &shown, uint32_t key, const char *text) {
        if (key != 0) {
            shown.show(key, text);
        } else {
            shown.undo();
        }
    }

    char title_[64] = {};
    char artist_[64] = {};
    TextReplacement shownTitle_;
    TextReplacement shownArtist_;
};

class MyMusic {
  public:
    void update() {
        const bool isReading = Music::isReadingFolder(); /* there are no songs meanwhile */
        if (!isReading && (awaitsSongs_ || order_.size() != Music::songCount())) {
            awaitsSongs_ = false;
            takeSongs();
        }
        if (isOn()) {
            stations_.show();
        }
        updateTexts();
        wasHeard_ = wasHeard_ || (isOn() && isHeard());
        switch (state_) {
        case State::Off:
            break;
        case State::Tuning:
            waitForStation();
            break;
        case State::On:
            followWheel();
            if (!Music::isReadingFolder()) {
                goOn();
            }
            break;
        case State::Leaving:
            if (MyStations::placeOf(stationNow()) < 0 || hasWaited()) {
                leave();
            }
            break;
        }
    }

    /* Returns whether it is on now. */
    bool turnOn() {
        if (state_ == State::On || state_ == State::Tuning) {
            return true;
        }
        if (Music::stationCount() == 0) {
            char text[96];
            TextWriter(text).append("Put songs into ", files::music, " first.");
            showProblem(text);
            return false;
        }
        if (state_ == State::Off) {
            before_ = MyStations::placeOf(stationNow()) < 0 ? stationNow() : 0;
        }
        wasHeard_ = false;
        if (!stations_.show() || !tune()) {
            leave();
            return false;
        }
        replaceSounds();
        if (Music::state() == Music::State::Stopped) {
            startAnew();
        }
        return true;
    }

    /* The radio follows when it plays the music of the player. */
    void chooseStation(int32_t place) {
        if (place >= Music::stationCount()) {
            return;
        }
        TextWriter(myMusicStation).append(Music::stationName(place));
        if (place != Music::station()) {
            changeStation(place);
        }
        if (isOn() && !isHeard()) {
            tune();
        }
    }

    /* The station stays silent until the radio has left it. */
    void turnOff() {
        if (state_ == State::Off || state_ == State::Leaving) {
            return;
        }
        stopSong();
        if (MyStations::placeOf(stationNow()) >= 0) {
            using Power = RadioRequest::Power;
            askRadio(before_ != 0 ? RadioRequest{.station = before_}
                                  : RadioRequest{.power = Power::Off, .sound = Power::Off});
        }
        begin(State::Leaving);
    }

    void choose(int32_t song) {
        if (state_ == State::On && !isHeard()) {
            tune();
        }
        order_.moveTo(song);
        play(song);
    }

    void readFolder() {
        awaitsSongs_ = true;
        Music::readFolder();
    }

    void skip(int32_t places) { play(order_.step(places)); }

    /* After the songs or their order changed. */
    void arrange() {
        if (song_ >= 0) {
            song_ = find(name_);
        }
        order_.arrange(Music::songCount(), myMusicShuffle, song_);
    }

    [[nodiscard]] bool isOn() const { return state_ == State::On || state_ == State::Tuning; }
    [[nodiscard]] const SongTexts &texts() const { return texts_; }
    [[nodiscard]] bool isOff() const { return state_ == State::Off; }

  private:
    enum class State : uint8_t { Off, Tuning, On, Leaving };

    /* For a station that the player did not only pass on the way. */
    static constexpr uint32_t enoughFrames = 15;

    void begin(State state) {
        state_ = state;
        began_ = frameNumber();
    }

    [[nodiscard]] bool hasWaited() const {
        constexpr uint32_t patience = 180; /* frames */
        return frameNumber() - began_ > patience;
    }

    /* Whether the radio plays the station that is chosen. */
    static bool isHeard() { return stationNow() == MyStations::at(Music::station()); }

    bool tune() {
        tunedFrom_ = stationNow();
        if (!tuneRadio(MyStations::at(Music::station()))) {
            return false;
        }
        begin(State::Tuning);
        return true;
    }

    /* The hidden stations have songs of their own, which nobody hears. */
    void updateTexts() {
        const bool isMine = isOn() && MyStations::placeOf(stationNow()) >= 0;
        if (isMine && !isHeard()) {
            texts_.clear();
        } else if (song_ >= 0 && texts_.title()[0] == '\0') {
            texts_.set(song_);
        }
        texts_.update(isMine);
    }

    void stopSong() {
        Music::stop();
        song_ = -1;
        texts_.clear();
    }

    static void replaceSounds() {
        uint16_t numbers[Music::mostStations];
        for (int32_t i = 0; i < Music::mostStations; i++) {
            numbers[i] = soundNumberOf(MyStations::at(i));
        }
        Music::replaceStations(numbers);
    }

    /* Its songs come a moment later, and then the first one starts. */
    void changeStation(int32_t place) {
        stopSong();
        startsAnew_ = true;
        awaitsSongs_ = true;
        place_ = place;
        Music::chooseStation(place);
    }

    /* The player can also change to another one of these stations on the wheel of the game. The songs of one that is
     * only passed on the way are not read. */
    void followWheel() {
        const int32_t heard = MyStations::placeOf(stationNow());
        const bool isOther = heard >= 0 && heard < Music::stationCount() && heard != Music::station();
        Music::setPaused(isPaused || isOther);
        otherFrames_ = isOther ? otherFrames_ + 1 : 0;
        if (otherFrames_ > enoughFrames) {
            chooseStation(heard);
        }
    }

    /* After the folders were read. The station that the player chose may be at another place then, or gone. */
    void takeSongs() {
        if (Music::stationCount() == 0) {
            arrange();
            station_[0] = '\0';
            if (isOn()) {
                turnOff();
                showProblem("Your songs are not in the folder any more.");
            }
            return;
        }
        const int32_t chosen = findStation(myMusicStation);
        const int32_t place = chosen >= 0 ? chosen : clamp<int32_t>(findStation(station_), 0, Music::mostStations);
        if (place != Music::station()) {
            awaitsSongs_ = true;
            Music::chooseStation(place);
            return;
        }
        const bool hasMoved = place != place_;
        place_ = place;
        arrange();
        if (!sameText(station_, Music::stationName(place))) {
            TextWriter(station_).append(Music::stationName(place));
            startsAnew_ = true;
        }
        if (!isOn()) {
            return;
        }
        if (hasMoved && !isHeard() && MyStations::placeOf(stationNow()) >= 0) {
            tune();
        }
        if (startsAnew_) {
            startAnew();
        }
    }

    /* Waits for the songs when they are still read. */
    void startAnew() {
        startsAnew_ = Music::isReadingFolder();
        if (!startsAnew_ && order_.size() > 0) {
            play(myMusicShuffle ? order_.step(randomBelow(order_.size())) : order_.step(0));
        }
    }

    /* The player may turn the wheel of the game meanwhile, and then followWheel() goes on from there. */
    void waitForStation() {
        const StationId now = stationNow();
        const bool isOther = now != 0 && now != tunedFrom_ && !isHeard();
        otherFrames_ = isOther ? otherFrames_ + 1 : 0;
        if (isHeard() || otherFrames_ > enoughFrames) {
            otherFrames_ = 0;
            begin(State::On);
        } else if (hasWaited()) {
            const bool staysOn = wasHeard_;
            if (staysOn) {
                begin(State::On);
            } else {
                turnOff();
            }
            showProblem(staysOn || Player::current().vehicle()
                            ? "The radio did not change to your music."
                            : "On foot this works once a radio has played in a vehicle.");
        }
    }

    /* A file that does not work is left out, unless none of them does. */
    void goOn() {
        const Music::State now = Music::state();
        if (now == Music::State::Playing) {
            failures_ = 0;
            return;
        }
        if (now != Music::State::Ended && now != Music::State::Failed) {
            return;
        }
        failures_ += now == Music::State::Failed ? 1 : 0;
        if (failures_ < order_.size()) {
            skip(1);
        } else {
            failures_ = 0;
            turnOff();
            showProblem("None of the songs can be played.");
        }
    }

    void leave() {
        Music::replaceStations({});
        stations_.hide();
        state_ = State::Off;
    }

    void play(int32_t song) {
        if (song >= 0) {
            song_ = song;
            TextWriter(name_).append(Music::songName(song));
            texts_.set(song);
            Music::play(song);
        }
    }

    static int32_t findStation(const char *name) {
        for (int32_t i = 0; i < Music::stationCount(); i++) {
            if (sameText(Music::stationName(i), name)) {
                return i;
            }
        }
        return -1;
    }

    static int32_t find(const char *name) {
        for (int32_t i = 0; i < Music::songCount(); i++) {
            if (sameText(Music::songName(i), name)) {
                return i;
            }
        }
        return -1;
    }

    PlayOrder order_;
    SongTexts texts_;
    MyStations stations_;
    char station_[64] = {}; /* the folder that the songs are from */
    char name_[64] = {};    /* of the file, to find it again */
    int32_t song_ = -1;
    int32_t place_ = 0; /* of the station that the radio was to change to */
    int32_t failures_ = 0;
    uint32_t began_ = 0;
    uint32_t otherFrames_ = 0; /* how long the radio has been on another one of these stations */
    StationId before_ = 0;
    StationId tunedFrom_ = 0;
    State state_ = State::Off;
    bool wasHeard_ = false;    /* since it was turned on */
    bool awaitsSongs_ = false; /* the loader reads the folder */
    bool startsAnew_ = false;  /* once the songs are there */
};

MyMusic music;
bool isOn;
int32_t stationChoice;
const char *stationNames[Music::mostStations + 1] = {"-", nullptr};

void pause(bool isWanted) {
    isPaused = isWanted;
    Music::setPaused(isWanted);
}

void turnOnOrOff() {
    pause(false);
    if (isOn) {
        isOn = music.turnOn();
    } else {
        music.turnOff();
    }
}

/* Also starts the music when it is off. */
void playSong(const Item &item) {
    const auto song = static_cast<int32_t>(&item - songRowItems);
    isOn = music.turnOn();
    if (isOn) {
        pause(false);
        music.choose(song);
    }
}

void writeMinutes(TextWriter &out, int32_t seconds) {
    constexpr int32_t minute = 60;
    out.append(seconds / minute, seconds % minute < 10 ? ":0" : ":", seconds % minute);
}

void writeTime(TextWriter &out) {
    if (Music::state() != Music::State::Playing) {
        out.append("-");
        return;
    }
    writeMinutes(out, Music::time());
    if (Music::length() > 0) {
        out.append(" / ");
        writeMinutes(out, Music::length());
    }
}

void writePlaying(TextWriter &out, const char *text) {
    out.append(Music::state() != Music::State::Stopped && text[0] != '\0' ? text : "-");
}

void openSongs(const Page &page);

Page songsPage = {.title = "Choose a song", .opened = openSongs};

void openSongs(const Page & /*page*/) {
    static constexpr Item none[] = {
        Info("No songs", [](TextWriter &out) { out.append("in the folder"); }),
    };
    const auto count = clamp<int32_t>(Music::songCount(), 0, mostSongRows);
    for (int32_t i = 0; i < count; i++) {
        const char *const artist = Music::songArtist(i);
        songRowItems[i] = Action(Music::songTitle(i), playSong).id(Music::songName(i));
        if (artist[0] != '\0') {
            songRowItems[i] = songRowItems[i].about(artist).foundBy(artist);
        }
    }
    songsPage.items = count > 0 ? List<const Item>(songRowItems, count) : List<const Item>(none);
}

constexpr Item items[] = {
    Toggle("My music on the radio", isOn).onChange(turnOnOrOff).about("Puts your own stations on the radio wheel"),
    Choice("Station", stationChoice, stationNames)
        .onChange([] { music.chooseStation(stationChoice); })
        .about("Each folder with songs is a station of its own"),
    Submenu("Choose a station", myStationsPage).about("With their pictures"),
    Submenu("Choose a song", songsPage).about("All songs of this station"),
    Section("Now playing"),
    Info("Song", [](TextWriter &out) { writePlaying(out, music.texts().title()); }),
    Info("Artist", [](TextWriter &out) { writePlaying(out, music.texts().artist()); }),
    Info("Time", writeTime),
    Toggle("Pause", isPaused)
        .onChange([] { Music::setPaused(isPaused); })
        .about("My music stops until you switch this off"),
    Action("Next song",
           [] {
               if (music.isOn()) {
                   music.skip(1);
               }
           }),
    Action("Previous song",
           [] {
               if (music.isOn()) {
                   music.skip(-1);
               }
           }),
    Toggle("Shuffle", myMusicShuffle).onChange([] { music.arrange(); }).about("Plays the songs in a random order"),
    Section("Folder"),
    Info("Folder", [](TextWriter &out) { out.append(files::music); })
        .about("Songs and folders with songs belong here on the console"),
    Info("Songs", [](TextWriter &out) { out.append(Music::songCount()); }).about("How many this station has"),
    Action("Look for new songs", [] { music.readFolder(); })
        .about("Press this after you changed something in the folder"),
};

} // namespace

const Page myMusicPage = {.title = "My music", .items = items};

void updateMyMusic() {
    if (areKnown(needs<myMusicNeeds>)) {
        music.update();
        isOn = music.isOn();
        MyStations::writeNames(stationNames);
        stationChoice = Music::station() < Music::stationCount() ? Music::station() : 0;
    }
}

bool stopMyMusic() {
    music.turnOff();
    return music.isOff();
}

/* Also starts the music when it is off. */
void playMyStation(int32_t place) {
    music.chooseStation(place);
    isOn = music.turnOn();
    if (isOn) {
        pause(false);
    }
}
