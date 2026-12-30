#include "teleport/teleport.hpp"

#include "common/fixed_list.hpp"
#include "teleport/maps.hpp"
#include "teleport/scenes.hpp"

using namespace ol;

namespace {

/* What the game says about a part of the world. */
enum class MapState : uint8_t { On, Ignored, Removed, Off, Unknown };

/* The game's table with the states. The low 7 bits of an id are its tag, and the bits above choose the group. */
struct StateGroup {
    static constexpr uint32_t size = 16;
    static constexpr uint8_t empty = 0x80;

    struct Slot {
        uint64_t id;
        uint32_t unknown1;
        uint32_t isKnown;
        uint64_t unknown2;
        MapState state;
    };

    uint8_t tags[size];
    Slot slots[size];
};

static_assert(sizeof(StateGroup) == 0x210, "a group must match the game");

MapState stateOf(uint64_t id) {
    const uintptr_t table = memory::readPointer(menu::addresses::mapStates.get());
    const auto groups = memory::read<uint32_t>(menu::addresses::mapStateGroups.get());
    if (!table || groups == 0 || (groups & (groups - 1)) != 0) {
        return MapState::Unknown;
    }
    for (uint32_t i = 0; i < groups; i++) {
        const uint64_t index = ((id >> 7U) + i) & (groups - 1);
        const auto group = memory::read<StateGroup>(table + (index * sizeof(StateGroup)));
        bool isFull = true;
        for (uint32_t slot = 0; slot < StateGroup::size; slot++) {
            if (group.tags[slot] == (id & 0x7fU) && group.slots[slot].id == id) {
                return group.slots[slot].isKnown != 0 ? group.slots[slot].state : MapState::Unknown;
            }
            isFull = isFull && group.tags[slot] != StateGroup::empty;
        }
        if (!isFull) {
            break;
        }
    }
    return MapState::Unknown;
}

void setState(uint64_t id, MapState state) {
    if (state == MapState::On) {
        menu::natives::mapOn.call(id);
    } else if (state == MapState::Removed) {
        menu::natives::mapRemove.call(id);
    } else {
        menu::natives::mapOff.call(id);
    }
}

/* Remembers what it changed, to put it back. */
class MapChanges {
  public:
    [[nodiscard]] bool isEmpty() const { return changes_.isEmpty(); }

    void switchPart(uint64_t id, bool on) {
        const MapState state = stateOf(id);
        const bool canChange = state != MapState::Unknown && state != MapState::Ignored;
        if (!canChange || (state == MapState::On) == on || changes_.isFull()) {
            return;
        }
        setState(id, on ? MapState::On : MapState::Off);
        changes_.add({.id = id, .before = state});
    }

    void putBack() {
        while (!changes_.isEmpty()) {
            const int32_t last = changes_.size() - 1;
            setState(changes_[last].id, changes_[last].before);
            changes_.remove(last);
        }
    }

  private:
    struct Change {
        uint64_t id = 0;
        MapState before = MapState::Unknown;
    };

    FixedList<Change, 64> changes_;
};

MapChanges changes;
Vec3 wayBack;
Task arrival;

void goTo(const HiddenMap &map) {
    constexpr Vec3 middle = {.z = 1.0F}; /* of the player, above the floor */
    constexpr float usualHeight = 20.0F; /* the world is loaded around it */
    if (map.floor.z > HiddenMap::noHeight) {
        Player::teleport(map.floor + middle, Arrival::OnFloor);
    } else {
        Player::teleport({.x = map.floor.x, .y = map.floor.y, .z = usualHeight}, Arrival::Ground);
    }
}

void load(const Item &item) {
    constexpr Wait untilShown = {.frames = 45};
    const auto &map = item.context<HiddenMap>();
    if (changes.isEmpty()) {
        wayBack = Player::current().position();
    }
    changes.putBack();
    for (int32_t i = 0; i < map.off + map.on; i++) {
        changes.switchPart(mapNeighbours[map.neighbour + i], i >= map.off);
    }
    changes.switchPart(map.id, true);
    arrival.cancel();
    arrival = Scheduler::later(untilShown, [place = &map] { goTo(*place); });
}

void leave() {
    if (changes.isEmpty()) {
        showProblem("No hidden map is loaded.");
        return;
    }
    changes.putBack();
    arrival.cancel();
    Player::teleport(wayBack);
}

constexpr const OffsetId *mapNeeds =
    needs<menu::natives::mapOn, menu::natives::mapOff, menu::natives::mapRemove, menu::addresses::mapStates,
          menu::addresses::mapStateGroups, Player::teleportNeeds>;

constexpr int32_t mostGroups = 6;

Item mapItems[MapGroup::most];
Page groupPages[mostGroups];
Item items[mostGroups + 2]; /* and the way back, and the scenes */

void openGroup(const Page &page) {
    const MapGroup &group = mapGroups[static_cast<int32_t>(&page - groupPages)];
    for (int32_t i = 0; i < group.count; i++) {
        const HiddenMap &map = hiddenMaps[group.first + i];
        mapItems[i] = Action(Name{map.name}, load).with(&map).needs(mapNeeds);
    }
}

void openScenes(const Page & /*page*/) {
    for (int32_t i = 0; i < worldScenes.size(); i++) {
        const HiddenMap &map = worldScenes[i];
        mapItems[i] = Action(map.name, load).with(&map).needs(mapNeeds);
    }
}

Page scenesPage;

void openGroups(const Page & /*page*/) {
    items[0] = Action("Leave the hidden map", leave)
                   .foundBy("unload back")
                   .needs(mapNeeds)
                   .about("Brings you back to where you were, and takes the place away again");
    for (int32_t i = 0; i < mostGroups; i++) {
        const MapGroup &group = mapGroups[i];
        groupPages[i] = {.title = group.name, .items = {mapItems, group.count}, .opened = openGroup};
        items[i + 1] = Submenu(group.name, groupPages[i]);
    }
    scenesPage = {.title = "Parties & scenes", .items = {mapItems, worldScenes.size()}, .opened = openScenes};
    items[mostGroups + 1] =
        Submenu("Parties & scenes", scenesPage).about("People and things that are only there in some missions");
}

} // namespace

const Page hiddenMapsPage = {.title = "Hidden maps", .items = items, .opened = openGroups};
