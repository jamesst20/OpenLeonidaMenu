#include "spooner/spooner.hpp"

#include "common/map_mark.hpp"
#include "common/spawned.hpp"
#include "spooner/around.hpp"
#include "spooner/made.hpp"
#include "spooner/objects.hpp"
#include "spooner/peds.hpp"

using namespace ol;

namespace {

bool isHeld; /* whether they stay in place when something hits them */
Spawned<Entity, 64> placed;

void hold(const Entity &prop) {
    menu::natives::entityHold.call(prop, isHeld);
}

void appeared(const Entity &prop) {
    if (!prop) {
        showProblem("The object did not load. Try again.");
        return;
    }
    natives::entityKeep.call(prop, true, 0);
    hold(prop);
    placed.add(prop);
}

void deleteLastObject() {
    if (!placed.removeLast()) {
        showProblem("There is nothing to remove.");
    }
}

void deleteLastSpawned() {
    if (!deleteLastPed()) {
        showProblem("There is nobody to remove.");
    }
}

void deleteSpawnedPeds() {
    if (!deleteAllPeds()) {
        showProblem("There is nobody to remove.");
    }
}

void deleteEverything() {
    placed.removeAll();
    deleteAllPeds();
}

void changeHold() {
    placed.forgetGone();
    for (const Entity &prop : placed) {
        hold(prop);
    }
}

/* --- On the map ------------------------------------------------------------------------------ */

bool isOnMap;

template <int32_t most> class Marks {
  public:
    template <typename T> void show(List<const T> entities) {
        int32_t used = 0;
        for (const T &entity : entities) {
            if (used < most) {
                marks_[used].show(objectPosition(entity.object()));
                used++;
            }
        }
        hideFrom(used);
    }

    void hide() { hideFrom(0); }

  private:
    void hideFrom(int32_t first) {
        for (int32_t i = first; i < most; i++) {
            marks_[i].hide();
        }
    }

    MapMark marks_[most];
};

Marks<64> objectMarks;
Marks<32> pedMarks;

void frame() {
    constexpr uint32_t framesBetween = 30;
    if (!isOnMap) {
        objectMarks.hide();
        pedMarks.hide();
    } else if (frameNumber() % framesBetween == 0) {
        placed.forgetGone();
        objectMarks.show<Entity>(placed);
        pedMarks.show(spawnedPeds());
    }
}

/* --- The page -------------------------------------------------------------------------------- */

extern Page objectsPage;

void openGroups(const Page & /*page*/) {
    static Catalog objects;
    objects = {
        .groups = objectGroups,
        .choose = [](const CatalogEntry &entry) { spawnObject(entry.id); },
        .needs = needs<propNeeds>,
    };
    objects.open(objectsPage);
}

Page objectsPage = {.title = "Add objects", .opened = openGroups, .keepsRows = true};

constexpr Setting settings[] = {
    {"freeze_objects", isHeld, false},
    {"spooner_on_map", isOnMap, false},
};

constexpr const OffsetId *removeNeeds = needs<Entity::removeNeeds>;

constexpr Item spawnObjectItems[] = {
    Submenu("Add objects", objectsPage)
        .foundBy("spawn props")
        .about("Things of the game, by group; they appear in front of you"),
};

constexpr Item spawnedThingItems[] = {
    Submenu("Everything I added", madePage)
        .foundBy("spawned delete")
        .needs(needs<menu::natives::entityAttached>)
        .about("Go to each one, bring it to you or remove it"),
    Toggle("Freeze my objects", isHeld)
        .foundBy("spawned")
        .onChange(changeHold)
        .needs(needs<menu::natives::entityHold>)
        .about("They stay in place when something hits them"),
    Toggle("Show what I added on the map", isOnMap)
        .foundBy("spawned blips")
        .needs(needs<mapMarkNeeds>)
        .about("A mark for each object, person and animal that you added"),
    Action("Remove the last object", deleteLastObject)
        .foundBy("delete spawned")
        .needs(removeNeeds)
        .about("The one you added last"),
    Action("Remove all my objects", [] { placed.removeAll(); })
        .foundBy("delete spawned")
        .needs(removeNeeds)
        .about("Only those that you added"),
    Action("Remove the last person", deleteLastSpawned)
        .foundBy("delete ped spawned")
        .needs(removeNeeds)
        .about("Or the last animal, if you added that later"),
    Action("Remove my people & animals", deleteSpawnedPeds)
        .foundBy("delete peds spawned")
        .needs(removeNeeds)
        .about("Those that you added, and the raining animals"),
    Action("Remove everything I added", deleteEverything)
        .foundBy("delete spawned")
        .needs(removeNeeds)
        .about("All my objects, people and animals; vehicles and bodyguards stay"),
};

} // namespace

void spawnObject(uint64_t model) {
    constexpr float distance = 4.0F; /* metres */
    constexpr float below = 0.8F;
    const Player player = Player::current();
    const Vec3 forward = player.forward();
    const Vec3 step = {.x = forward.x * distance, .y = forward.y * distance, .z = -below};
    if (!requestProp({.model = model, .position = player.position() + step, .forward = forward}, appeared)) {
        showProblem("Wait for the last object to appear.");
    }
}

const Feature spoonerFeature = {.settings = settings, .frame = frame};

const Rows spawnObjectRows = spawnObjectItems;
const Rows spawnedThingRows = spawnedThingItems;
