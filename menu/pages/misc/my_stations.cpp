#include "misc/my_stations.hpp"

using namespace ol;

namespace {

/* All of them have nothing but songs, so there is always a sound to replace. The first four have the same ones, which
 * no station of the player has. */
constexpr StationId carriers[Music::mostStations] = {
    0x3844b720, 0x1832c067, 0x13302f6d, 0xf990f970, 0x908ff862, 0x83d7b97a, 0xc66a23db, 0xef250100,
};

} // namespace

StationId MyStations::at(int32_t place) {
    return List<const StationId>(carriers).contains(place) ? carriers[place] : 0;
}

int32_t MyStations::placeOf(StationId station) {
    for (int32_t i = 0; i < Music::mostStations; i++) {
        if (carriers[i] == station) {
            return i;
        }
    }
    return -1;
}

const char *MyStations::nameOf(int32_t place) {
    const char *const name = Music::stationName(place);
    return name[0] != '\0' ? name : "My music";
}

void MyStations::writeNames(const char *(&names)[Music::mostStations + 1]) {
    for (int32_t i = 0; i < Music::mostStations; i++) {
        names[i] = i < Music::stationCount() ? nameOf(i) : nullptr;
    }
    names[0] = names[0] ? names[0] : "-";
}

bool MyStations::show() {
    const int32_t count = Music::stationCount();
    const bool isDone = putOnTheWheel(count);
    showNames(count);
    showTiles(count);
    return isDone;
}

void MyStations::hide() {
    tiles_.takeBack();
    putOnTheWheel(0);
    for (Place &place : places_) {
        place.name.undo();
    }
}

/* They come last on the wheel, in their own order. */
bool MyStations::putOnTheWheel(int32_t count) {
    constexpr uint32_t firstOrder = 98000;
    bool isDone = true;
    for (int32_t i = 0; i < Music::mostStations; i++) {
        Place &place = places_[i];
        const bool isWanted = i < count;
        if (isWanted == place.isShown) {
            continue;
        }
        const uint32_t order = isWanted ? firstOrder + static_cast<uint32_t>(i) : place.order;
        const uint32_t before = moveOnTheWheel(at(i), order);
        if (setOnTheWheel(at(i), isWanted)) {
            place.isShown = isWanted;
            namedAt_ = 0;
            place.order = before;
        } else {
            isDone = false;
        }
    }
    return isDone;
}

/* Looking for the texts goes through all files of the game, so that is only done now and then. */
void MyStations::showNames(int32_t count) {
    constexpr uint32_t framesBetween = 60;
    if (namedAt_ != 0 && frameNumber() - namedAt_ < framesBetween) {
        return;
    }
    namedAt_ = frameNumber();
    const TextFile texts = stationTexts();
    for (int32_t i = 0; i < count; i++) {
        places_[i].name.show(texts, at(i), nameOf(i));
    }
}

void MyStations::showTiles(int32_t count) {
    StationTile tiles[Music::mostStations] = {};
    for (int32_t i = 0; i < count; i++) {
        tiles[i] = {.station = at(i), .nameKey = at(i), .picture = Music::stationPicture(i)};
        if (tiles[i].picture != 0) {
            Music::lendPictures();
        }
    }
    tiles_.add({tiles, count});
}

/* --- The page -------------------------------------------------------------------------------- */

namespace {

struct Row {
    int32_t place;
    char songs[16];
};

Row rows[Music::mostStations];
Item items[Music::mostStations];

Texture pictureOf(const Item &item) {
    return {.name = item.hasContext() ? Music::stationPicture(item.context<Row>().place) : 0, .square = true};
}

void writeFacts(PictureFacts &out, const Item &item) {
    if (item.hasContext()) {
        TextWriter(out.caption).append(item.context<Row>().songs);
    }
}

bool isChosen(const Item &item) {
    return item.context<Row>().place == Music::station();
}

void openStations(const Page & /*page*/) {
    static constexpr Item none[] = {
        Info("No stations", [](TextWriter &out) { out.append("in the folder"); }),
    };
    const int32_t count = Music::stationCount();
    for (int32_t i = 0; i < count; i++) {
        const int32_t songs = Music::songCountOf(i);
        rows[i].place = i;
        TextWriter(rows[i].songs).append(songs, songs == 1 ? " song" : " songs");
        items[i] = Action(MyStations::nameOf(i), [](const Item &item) { playMyStation(item.context<Row>().place); })
                       .with(&rows[i])
                       .checkedWhile(isChosen);
    }
    myStationsPage.items = count > 0 ? List<const Item>(items, count) : List<const Item>(none);
}

} // namespace

Page myStationsPage = {.title = "Choose a station", .opened = openStations, .picture = pictureOf, .facts = writeFacts};
