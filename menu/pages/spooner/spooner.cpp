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
        showHelp("The object did not load. Try again.");
        return;
    }
    natives::entityKeep.call(prop, true, 0);
    hold(prop);
    placed.add(prop);
}

void deleteLastObject() {
    if (!placed.removeLast()) {
        showHelp("Nothing to delete.");
    }
}

void deleteLastSpawned() {
    if (!deleteLastPed()) {
        showHelp("Nobody to delete.");
    }
}

void deleteSpawnedPeds() {
    if (!deleteAllPeds()) {
        showHelp("Nobody to delete.");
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

uint32_t favourites[50];

void openGroups(const Page & /*page*/) {
    static Catalog objects;
    objects = {
        .groups = objectGroups,
        .choose = [](const CatalogEntry &entry) { spawnObject(entry.id); },
        .needs = needs<propNeeds>,
        .favourites = favourites,
    };
    objects.open(objectsPage);
}

Page objectsPage = {.title = "Spawn objects", .opened = openGroups, .keepsRows = true};

constexpr Setting settings[] = {
    {"freeze_objects", isHeld, false},
    {"spooner_on_map", isOnMap, false},
    {"favourite_objects", favourites},
};

constexpr const OffsetId *removeNeeds = needs<Entity::removeNeeds>;

constexpr Item items[] = {
    Submenu("Spawn objects", objectsPage),
    Submenu("Spawn peds & animals", pedsPage),
    Submenu("Animals", animalsPage),
    Submenu("Objects around me", aroundPage).about("Shows what stands within 40 m; go there, copy it or delete it"),
    Submenu("Everything I spawned", madePage)
        .needs(needs<menu::natives::entityAttached>)
        .about("Go to each one, bring it to you or delete it"),
    Section("Remove Entities"),
    Action("Delete last object", deleteLastObject).needs(removeNeeds),
    Action("Delete all objects", [] { placed.removeAll(); }).needs(removeNeeds),
    Action("Delete last ped", deleteLastSpawned).needs(removeNeeds),
    Action("Delete spawned peds & animals", deleteSpawnedPeds).needs(removeNeeds).about("The raining animals too"),
    Action("Delete everything spawned", deleteEverything)
        .needs(removeNeeds)
        .about("All objects, people and animals; vehicles stay"),
    Section("Settings"),
    Toggle("Freeze spawned objects", isHeld)
        .onChange(changeHold)
        .needs(needs<menu::natives::entityHold>)
        .about("They stay in place when something hits them"),
    Toggle("Show spawned things on the map", isOnMap).needs(needs<mapMarkNeeds>),
};

} // namespace

void spawnObject(uint64_t model) {
    constexpr float distance = 4.0F; /* metres */
    constexpr float below = 0.8F;
    const Player player = Player::current();
    const Vec3 forward = player.forward();
    const Vec3 step = {.x = forward.x * distance, .y = forward.y * distance, .z = -below};
    if (!requestProp({.model = model, .position = player.position() + step, .forward = forward}, appeared)) {
        showHelp("Wait for the last object to appear.");
    }
}

const Feature spoonerFeature = {.settings = settings, .frame = frame};

const Page spoonerPage = {.title = "Object Spooner Menu", .items = items};
