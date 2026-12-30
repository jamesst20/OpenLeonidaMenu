#include "animations/behaviour.hpp"

#include "animations/people.hpp"
#include "bodyguard/bodyguard.hpp"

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

/* --- Face and walk --------------------------------------------------------------------------- */

constexpr const char *faceNames[] = {
    "Normal",   "Angry", "Furious", "Agitated", "Anxious", "Brave",     "Curious",      "Excited", "Nervous",
    "Panicked", "Sad",   "Scared",  "Shocked",  "Tired",   "Exhausted", "Sexy (Lucia)", nullptr,
};
constexpr uint32_t faces[] = {
    textKeyOf("default_angry"),   textKeyOf("default_furious"),   textKeyOf("default_agitated"),
    textKeyOf("default_anxious"), textKeyOf("default_brave"),     textKeyOf("default_curious"),
    textKeyOf("default_excited"), textKeyOf("default_nervous"),   textKeyOf("default_panic"),
    textKeyOf("default_sad"),     textKeyOf("default_scared"),    textKeyOf("default_shocked"),
    textKeyOf("default_tired"),   textKeyOf("default_exhausted"), 0xd089ddca,
};
static_assert(count(faceNames) == count(faces) + 2, "one name for each face");

constexpr const char *walkNames[] = {"Normal", "Slow zombie", "Fast zombie", nullptr};
constexpr uint32_t walks[] = {0, 0xb4de951e, 0x49ffcfdb};
static_assert(count(walkNames) == count(walks) + 1, "one name for each walk");

int32_t face;
int32_t walk;
bool guardsToo;
bool isReadyToFight;

void setFace(const Person &person, int32_t chosen) {
    constexpr int32_t untilCleared = -1;
    constexpr int32_t strongest = 4;
    if (chosen == 0) {
        menu::natives::pedClearMood.call(person);
    } else {
        menu::natives::pedMood.call(person, faces[chosen - 1], Handle{}, untilCleared, strongest);
    }
}

void setWalk(const Person &person, int32_t chosen) {
    menu::natives::pedWalkStyle.call(person, walks[chosen]);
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

Look faceLook(face, setFace);
Look walkLook(walk, setWalk);

EntitySwitch fightStance(isReadyToFight, [](const Entity &player, bool on) {
    constexpr int32_t whileItLasts = -1;
    menu::natives::pedFightStance.call(player, on ? 1 : 0, whileItLasts);
});

void frame() {
    const Player player = Player::current();
    if (!player) {
        return;
    }
    faceLook.update(player);
    walkLook.update(player);
    fightStance.update(player);
}

constexpr Setting settings[] = {
    {"face", face, faceNames, 0},
    {"walk", walk, walkNames, 0},
    {"face_guards", guardsToo, false},
    {"fight_stance", isReadyToFight, false},
};

constexpr Item items[] = {
    Choice("Face", face, faceNames)
        .needs(needs<menu::natives::pedMood, menu::natives::pedClearMood>)
        .about("The mood that you can see on your face"),
    Choice("Walk", walk, walkNames).needs(needs<menu::natives::pedWalkStyle>).about("How you walk"),
    Toggle("My bodyguards too", guardsToo).about("They get the same face and walk"),
    Toggle("Ready to fight", isReadyToFight)
        .needs(needs<menu::natives::pedFightStance>)
        .about("You stand with your fists up"),
};

} // namespace

Page thingsToDoPage = {.title = "Things to do", .opened = openThings, .keepsRows = true};
const Page facePage = {.title = "Face & walk", .items = items};
const Feature behaviourFeature = {.settings = settings, .frame = frame};
