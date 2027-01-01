#include "animations/behaviour.hpp"

#include "animations/people.hpp"
#include "bodyguard/bodyguard.hpp"
#include "common/entity_data.hpp"

using namespace ol;

namespace {

/* --- Things to do ---------------------------------------------------------------------------- */

constexpr CatalogEntry thing(const char *name, const char *gameName) {
    return {.name = name, .id = textKeyOf(gameName)};
}

constexpr CatalogEntry standing[] = {
    thing("Wait", "stand_wait"),
    thing("Smoke", "stand_smoke"),
    thing("Smoke a pipe", "stand_smoke_pipe"),
    thing("Drink", "stand_drink"),
    thing("Drink, drunk", "stand_drink_drunk"),
    thing("Cheer", "stand_cheer"),
    thing("Cheer with a drink", "stand_cheer_drink"),
    thing("Read a magazine", "stand_read_magazine"),
    thing("Use a tablet", "stand_tablet"),
    thing("Write in a notebook", "stand_write_notebook"),
    thing("Look through binoculars", "stand_binoculars"),
    thing("Take a selfie", "stand_mirror_selfie"),
    thing("Look at a shop window", "stand_browse_window"),
    thing("Fish", "stand_fishing"),
};

constexpr CatalogEntry leaning[] = {
    thing("On a wall", "lean_wall_back"),
    thing("On a wall, smoking", "lean_wall_back_smoke"),
    thing("On a wall, drinking", "lean_wall_back_drink"),
    thing("On a railing", "lean_railing"),
    thing("Over a railing", "lean_railing_front"),
    thing("Over a railing, smoking", "lean_railing_front_smoke"),
    thing("Over a railing, drinking", "lean_railing_front_drink"),
    thing("On a counter", "lean_counter"),
    thing("On a counter, texting", "lean_counter_texting"),
};

constexpr CatalogEntry sitting[] = {
    thing("Sit on the ground", "sit_ground"),
    thing("Sit and smoke", "sit_ground_smoke"),
    thing("Sit and drink", "sit_ground_drink"),
    thing("Sit and read a book", "sit_ground_read_book"),
    thing("Sit, bored", "sit_ground_bored"),
    thing("Sit on a kerb", "sit_curb"),
    thing("Sit on steps", "sit_steps"),
    thing("Sit on a ledge", "sit_ledge"),
    thing("Fish from a ledge", "sit_ledge_fishing"),
    thing("Squat", "squat_ground"),
    thing("Sleep on the ground", "lying_ground_homeless"),
};

constexpr CatalogEntry exercise[] = {
    thing("Stretch", "stand_stretch"),       thing("Stretch the arms", "stand_stretch_arms"),
    thing("Squats", "stand_squats"),         thing("Push-ups", "kneel_pushups_ground"),
    thing("Sit-ups", "lying_ground_situps"), thing("Plank", "lying_plank"),
    thing("Yoga", "sit_ground_yoga"),
};

constexpr CatalogEntry work[] = {
    thing("Stand guard", "stand_police_guard"),
    thing("Stand guard with a rifle", "stand_guard_rifle"),
    thing("Hammer on a wall", "stand_hammer_wall"),
    thing("Hammer on the ground", "kneel_hammer_ground"),
    thing("Drill in a wall", "stand_drill_wall"),
    thing("Weld", "kneel_weld_ground"),
    thing("Take photographs", "kneel_photograph"),
    thing("Look at something on the ground", "kneel_inspect_ground"),
    thing("Clean a window", "stand_clean_window"),
    thing("Mop the floor", "stand_mop_floor"),
    thing("Rake", "stand_rake"),
    thing("Blow leaves", "stand_leafblower"),
    thing("Water the lawn", "stand_hose_lawn"),
    thing("Pull out weeds", "kneel_weed"),
};

constexpr CatalogGroup thingsToDo[] = {
    {.name = "Standing", .entries = standing},
    {.name = "Leaning", .entries = leaning},
    {.name = "Sitting and lying", .entries = sitting},
    {.name = "Exercise", .entries = exercise},
    {.name = "Work", .entries = work},
};

void doThing(const CatalogEntry &entry) {
    constexpr int32_t untilStopped = -1;
    constexpr float anyTime = -1.0F;
    animated::choosePeople();
    const List<const Person> people = animated::readyPeople({.thing = entry.name});
    for (const Person &person : people) {
        menu::natives::pedDo.call(person, static_cast<uint32_t>(entry.id), untilStopped, 1, 0, anyTime, 0);
    }
    if (people.size() == 0) {
        animated::explainNobody();
    }
}

void openThings(const Page & /*page*/) {
    static Catalog catalog;
    static constexpr Item stop = Action("Stop", animated::stopPeople)
                                     .needs(needs<natives::pedStopTasks>)
                                     .about("Those you chose move normally again");
    catalog = {
        .groups = thingsToDo,
        .choose = doThing,
        .needs = needs<menu::natives::pedDo, natives::pedStopTasks, nearbyNeeds>,
        .above = &stop,
    };
    catalog.open(thingsToDoPage);
}

/* --- Mood and walk --------------------------------------------------------------------------- */

constexpr const char *moodNames[] = {
    "Normal",    "Angry",        "Furious",  "Agitated", "Anxious",   "Brave",   "Curious",
    "Excited",   "Nervous",      "Panicked", "Sad",      "Scared",    "Shocked", "Tired",
    "Exhausted", "Sexy (Lucia)", "Cautious", "Relaxed",  "In combat", "Baffled", nullptr,
};
constexpr uint32_t moods[] = {
    textKeyOf("default_angry"),
    textKeyOf("default_furious"),
    textKeyOf("default_agitated"),
    textKeyOf("default_anxious"),
    textKeyOf("default_brave"),
    textKeyOf("default_curious"),
    textKeyOf("default_excited"),
    textKeyOf("default_nervous"),
    textKeyOf("default_panic"),
    textKeyOf("default_sad"),
    textKeyOf("default_scared"),
    textKeyOf("default_shocked"),
    textKeyOf("default_tired"),
    textKeyOf("default_exhausted"),
    0xd089ddca,
    textKeyOf("default_cautious"),
    0x6e528256,
    0x11e5d404,
    textKeyOf("default_wtf"),
};
static_assert(count(moodNames) == count(moods) + 2, "one name for each mood");

/* The game picks the walk from a set that belongs to the person, and by how they feel. */
struct Walk {
    uint32_t set = 0;
    uint32_t tag = 0;
    uint32_t value = 0;
};

constexpr const char *walkNames[] = {"Normal", "In heels", "Dazed", "Wounded", nullptr};
constexpr Walk walks[] = {
    {},
    {.set = 0x2fe5af54},
    {.tag = textKeyOf("dazed"), .value = 0x3f800000},
    {.tag = 0x020cd766, .value = 3},
};
static_assert(count(walkNames) == count(walks) + 1, "one name for each walk");

int32_t mood;
int32_t walk;
bool guardsToo;

void setMood(const Person &person, int32_t chosen) {
    constexpr int32_t untilCleared = -1;
    constexpr int32_t strongest = 4;
    if (chosen == 0) {
        menu::natives::pedClearMood.call(person);
    } else {
        menu::natives::pedMood.call(person, moods[chosen - 1], Handle{}, untilCleared, strongest);
    }
}

void writeTag(const Person &person, uint32_t tag, uint32_t value) {
    constexpr uint32_t always = 0x8000;
    auto *const write =
        menu::addresses::animationTagWrite.function<void(uintptr_t tags, uint64_t tag, const void *value, uint32_t)>();
    if (const uintptr_t events = dataOf(person, menu::addresses::pedEvents)) {
        write(events + menu::values::eventsAnimationTags.get(), tag, &value, always);
    }
}

/* Somebody with another walk, and the set that is their own. */
struct Walker {
    Person person;
    int32_t chosen = 0;
    uint32_t ownSet = 0;
};

Walker walkers[32];

Walker *walkerOf(const Person &person) {
    Walker *unused = nullptr;
    for (Walker &walker : walkers) {
        if (walker.person == person) {
            return &walker;
        }
        if (walker.chosen == 0 || !walker.person) {
            unused = &walker;
        }
    }
    if (unused != nullptr) {
        *unused = {.person = person};
    }
    return unused;
}

/* The game may give them another set meanwhile: that is then their own. */
void changeSet(Walker &walker, uint32_t wanted) {
    const uintptr_t clothing = dataOf(walker.person, menu::addresses::pedClothing);
    const uintptr_t movement = dataOf(walker.person, menu::addresses::pedMovement);
    if (clothing == 0 || movement == 0) {
        return;
    }
    const uintptr_t place = clothing + menu::values::clothingWalkSet.get();
    const auto set = memory::read<uint32_t>(place);
    if (walks[walker.chosen].set == 0 || set != walks[walker.chosen].set) {
        walker.ownSet = set;
    }
    const uint32_t next = wanted != 0 ? wanted : walker.ownSet;
    if (next != set) {
        memory::write<uint32_t>(place, next);
        memory::write<uint8_t>(movement + menu::values::movementWalkSetChanged.get(), 1);
    }
}

void setWalk(const Person &person, int32_t chosen) {
    Walker *const walker = walkerOf(person);
    if (walker == nullptr) {
        return;
    }
    const Walk &before = walks[walker->chosen];
    const Walk &next = walks[chosen];
    changeSet(*walker, next.set);
    if (before.tag != 0 && before.tag != next.tag) {
        writeTag(person, before.tag, 0);
    }
    if (next.tag != 0) {
        writeTag(person, next.tag, next.value);
    }
    walker->chosen = chosen;
}

/* A choice for the player and maybe the guards. The game forgets it now and then, so it is repeated. */
class Look {
  public:
    using Set = void (*)(const Person &person, int32_t chosen);

    constexpr Look(const int32_t &chosen, Set set) : chosen_(chosen), set_(set) {}

    void update(const Player &player) {
        constexpr uint32_t repeatFrames = 120;
        if (player_ && player_ != player) {
            set_(player_, 0);
        }
        const bool onGuards = guardsToo && chosen_ != 0;
        const bool isNew = applied_ != chosen_ || onGuards_ != onGuards || player_ != player;
        if (!isNew && (chosen_ == 0 || frameNumber() % repeatFrames != 0)) {
            return;
        }
        if (applied_ != 0 || chosen_ != 0) {
            put(player, chosen_);
        }
        if (onGuards_ || onGuards) {
            onEachGuard(onGuards ? chosen_ : 0);
        }
        player_ = player;
        applied_ = chosen_;
        onGuards_ = onGuards;
    }

  private:
    void put(const Person &person, int32_t chosen) const {
        if (person.isAlive() && !person.isAnimal()) {
            set_(person, chosen);
        }
    }

    void onEachGuard(int32_t chosen) const {
        static const Look *look;
        static int32_t wanted;
        look = this;
        wanted = chosen;
        eachGuard([](const Person &guard) { look->put(guard, wanted); });
    }

    const int32_t &chosen_;
    Set set_;
    int32_t applied_ = 0;
    bool onGuards_ = false;
    Player player_;
};

Look moodLook(mood, setMood);
Look walkLook(walk, setWalk);

void frame() {
    const Player player = Player::current();
    if (!player) {
        return;
    }
    moodLook.update(player);
    walkLook.update(player);
}

constexpr Setting settings[] = {
    {"face", mood, moodNames, 0},
    {"walks_as", walk, walkNames, 0},
    {"face_guards", guardsToo, false},
};

constexpr Item items[] = {
    Choice("Mood", mood, moodNames)
        .needs(needs<menu::natives::pedMood, menu::natives::pedClearMood>)
        .about("It shows on your face, and some moods change how you stand and walk"),
    Choice("Walk", walk, walkNames)
        .needs(needs<menu::addresses::pedClothing, menu::addresses::pedMovement, menu::addresses::pedEvents,
                     menu::addresses::animationTagWrite>)
        .about("In heels is for Jason: Lucia walks like that when she wears heels"),
    Toggle("My bodyguards too", guardsToo).about("They get the same mood and walk"),
};

} // namespace

Page thingsToDoPage = {.title = "Things to do", .opened = openThings, .keepsRows = true};
const Page facePage = {.title = "Mood & walk", .items = items};
const Feature behaviourFeature = {
    .settings = settings,
    .frame = frame,
    .stop =
        [] {
            mood = 0;
            walk = 0;
            return true;
        },
};
