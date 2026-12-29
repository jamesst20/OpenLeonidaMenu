#include "common/fixed_list.hpp"
#include "common/game_marks.hpp"
#include "teleport/teleport.hpp"

using namespace ol;

namespace {

/* The marks on the map when the page was opened: one row for each name, with its marks to pick from, the nearest
 * first. The game changes its marks all the time, so the rows keep what they need. */
class MapLocations {
  public:
    void collect() {
        const Vec3 center = Player::current().position();
        reset();
        for (const GameMark &mark : GameMarks()) {
            const int32_t kind = mark.style != markStyles::waypoint ? kindOf(mark.name) : unnamed;
            if (kind != unnamed && !places_.add(Place(mark, kind, center))) {
                break;
            }
        }
        arrange();
        writeRows();
    }

    [[nodiscard]] List<const Item> rows() const { return {items_, kinds_.size()}; }

    /* After the player went somewhere else. The rows stay where they are. */
    void update() {
        if (isLeaving_ && !Player::isTeleporting()) {
            isLeaving_ = false;
            writeDistances();
        }
    }

    void reset() {
        places_.clear();
        kinds_.clear();
        keys_.clear();
        textSize_ = 0;
        isLeaving_ = false;
    }

  private:
    static constexpr int32_t mostPlaces = 800;
    static constexpr int32_t mostKinds = 128;
    static constexpr int32_t textRoom = 5000;
    static constexpr int32_t unnamed = -1;

    struct Place {
        uint32_t number = 0; /* of the mark */
        uint32_t name = 0;
        float x = 0.0F;
        float y = 0.0F;
        float z = 0.0F;
        float distance = 0.0F; /* when the page was opened */
        int32_t kind = 0;
        char text[8] = {}; /* the distance now */

        constexpr Place() = default;
        Place(const GameMark &mark, int32_t itsKind, const Vec3 &center)
            : number(mark.number), name(mark.name), x(mark.position.x), y(mark.position.y), z(mark.position.z),
              distance(center.distance(mark.position)), kind(itsKind) {}

        [[nodiscard]] Vec3 position() const { return {.x = x, .y = y, .z = z}; }
    };

    struct Kind {
        const char *name = nullptr;
        int32_t first = 0;
        int32_t count = 0;
        int32_t chosen = 0;
    };

    /* Several texts of the game can say the same. */
    struct Key {
        uint32_t name = 0;
        int32_t kind = unnamed;
    };

    int32_t kindOf(uint32_t name) {
        for (const Key &key : keys_) {
            if (key.name == name) {
                return key.kind;
            }
        }
        const char *text = name != 0 ? gameText(name) : nullptr;
        const int32_t kind = text && text[0] != '\0' ? kindNamed(text) : unnamed;
        keys_.add({.name = name, .kind = kind});
        return kind;
    }

    int32_t kindNamed(const char *text) {
        for (int32_t i = 0; i < kinds_.size(); i++) {
            if (sameText(kinds_[i].name, text)) {
                return i;
            }
        }
        const auto size = static_cast<int32_t>(textLength(text)) + 1;
        if (size > textRoom - textSize_ || kinds_.isFull()) {
            return unnamed;
        }
        /* A copy, because the game can unload its own at any time. */
        char *const copy = &texts_[textSize_];
        __builtin_memcpy(copy, text, static_cast<size_t>(size));
        textSize_ += size;
        kinds_.add({.name = copy});
        return kinds_.size() - 1;
    }

    /* Puts the kinds in the order of their nearest places, and the places of a kind next to each other. */
    void arrange() {
        sortPlaces([](const Place &a, const Place &b) { return a.distance < b.distance; });
        FixedList<Kind, mostKinds> sorted;
        int32_t newKinds[mostKinds];
        for (int32_t &kind : newKinds) {
            kind = unnamed;
        }
        for (Place &place : places_) {
            int32_t &kind = newKinds[place.kind];
            if (kind == unnamed) {
                kind = sorted.size();
                sorted.add({.name = kinds_[place.kind].name});
            }
            place.kind = kind;
            sorted[kind].count++;
        }
        kinds_ = sorted;
        sortPlaces([](const Place &a, const Place &b) { return a.kind < b.kind; });
        int32_t first = 0;
        for (Kind &kind : kinds_) {
            kind.first = first;
            first += kind.count;
        }
    }

    /* Those that are equal keep their order. */
    template <typename IsBefore> void sortPlaces(IsBefore isBefore) {
        for (int32_t i = 1; i < places_.size(); i++) {
            const Place moved = places_[i];
            int32_t to = i;
            for (; to > 0 && isBefore(moved, places_[to - 1]); to--) {
                places_[to] = places_[to - 1];
            }
            places_[to] = moved;
        }
    }

    void writeRows() {
        int32_t used = 0;
        for (int32_t i = 0; i < kinds_.size(); i++) {
            Kind &kind = kinds_[i];
            const char **const names = &names_[used];
            for (int32_t place = 0; place < kind.count; place++) {
                names_[used++] = places_[kind.first + place].text;
            }
            names_[used++] = nullptr;
            items_[i] = Choice(kind.name, kind.chosen, names)
                            .onConfirm(go)
                            .with(&kind)
                            .needs(needs<Player::teleportNeeds, menu::addresses::mapMarks>);
        }
        writeDistances();
    }

    void writeDistances() {
        constexpr float kilometre = 1000.0F;
        const Vec3 center = Player::current().position();
        for (Place &place : places_) {
            const float distance = center.distance(place.position());
            TextWriter text(place.text);
            if (distance < kilometre) {
                text.append(static_cast<int32_t>(distance), " m");
            } else {
                text.appendFixed(distance / kilometre, 1).append(" km");
            }
        }
    }

    static void go(const Item &item);

    FixedList<Place, mostPlaces> places_;
    FixedList<Kind, mostKinds> kinds_;
    FixedList<Key, mostKinds * 2> keys_;
    const char *names_[mostPlaces + mostKinds] = {}; /* the distances of each kind end with nullptr */
    Item items_[mostKinds];
    char texts_[textRoom] = {};
    int32_t textSize_ = 0;
    bool isLeaving_ = false;
};

MapLocations locations;

/* A mark can move, such as that of a vehicle. */
void MapLocations::go(const Item &item) {
    const auto &kind = item.context<Kind>();
    const Place &chosen = locations.places_[kind.first + kind.chosen];
    const GameMark now = GameMarks().find(chosen.number);
    const bool isSame = now.name == chosen.name;
    locations.isLeaving_ = teleportToMark(isSame ? now.position : chosen.position());
}

const Item nothing[] = {Info("Nothing", [](TextWriter &out) { out.append("on the map"); })};

} // namespace

Page mapLocationsPage = {
    .title = "Nearest on the map",
    .opened =
        [](const Page & /*page*/) {
            locations.collect();
            const List<const Item> rows = locations.rows();
            mapLocationsPage.items = rows.size() > 0 ? rows : List<const Item>(nothing);
        },
};

const Feature mapLocationsFeature = {
    .init = [] { locations.reset(); },
    .frame = [] { locations.update(); },
};
