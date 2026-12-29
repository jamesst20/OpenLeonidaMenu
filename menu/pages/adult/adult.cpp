#include "adult/adult.hpp"

#include "animations/animations.hpp"
#include "animations/clip.hpp"
#include "animations/clips.hpp"
#include "bodyguard/bodyguard.hpp"
#include "common/fixed_list.hpp"
#include "misc/nearby_pick.hpp"

using namespace ol;

namespace {

/* --- Clothes --------------------------------------------------------------------------------- */

constexpr int32_t mostGarments = 48; /* on one person */
constexpr int32_t mostJobs = 64;
constexpr int32_t mostSaved = 2; /* clothes for putting back: only those of the two characters are kept */

struct Undressed {
    Person person;
    uint64_t model;
    FixedList<ClothesPiece, mostGarments> garments;
};

struct ClothesJob {
    Person person;
    bool dress;
    bool remember;
};

/* The game changes clothes one person at a time, and needs some frames for each. */
class ClothesChange {
  public:
    void strip(const Person &person, bool remember = true) { queue(person, false, remember); }

    /* Returns false when there are no clothes saved for them. */
    bool dress(const Person &person) {
        if (!savedFor(person)) {
            return false;
        }
        queue(person, true, false);
        return true;
    }

    void frame() {
        if (waiting_.isEmpty() || Clothes::isChanging()) {
            return;
        }
        const ClothesJob job = waiting_[0];
        waiting_.remove(0);
        const Person person = job.person;
        if (!person || !person.isAlive()) {
            return;
        }
        if (!job.dress) {
            if (job.remember) {
                remember(person);
            }
            if (!person.clothes().strip()) {
                showProblem("No ped was stripped");
            }
            return;
        }
        const Undressed *const saved = savedFor(person);
        if (saved && !person.clothes().change(saved->garments, {})) {
            showProblem("The game did not accept these clothes.");
        }
    }

    void forget() {
        waiting_.clear();
        saved_.clear();
    }

  private:
    Undressed *find(const Person &person) {
        for (Undressed &saved : saved_) {
            if (saved.person == person) {
                return &saved;
            }
        }
        return nullptr;
    }

    const Undressed *savedFor(const Person &person) const {
        const uint64_t model = person.model();
        for (const Undressed &saved : saved_) {
            if (saved.person == person && saved.model == model && !saved.garments.isEmpty()) {
                return &saved;
            }
        }
        return nullptr;
    }

    void queue(const Person &person, bool dress, bool remember) {
        if (!person || person.isAnimal()) {
            return;
        }
        for (const ClothesJob &job : waiting_) {
            if (job.person == person && job.dress == dress && job.remember == remember) {
                return;
            }
        }
        waiting_.add({.person = person, .dress = dress, .remember = remember});
    }

    void remember(const Person &person) {
        static ClothesPiece room[mostClothesOnPerson];
        const List<ClothesPiece> worn = person.clothes().garments(room);
        if (worn.size() == 0) {
            return; /* already naked: keep the clothes from before */
        }
        Undressed *saved = find(person);
        if (!saved) {
            if (saved_.isFull()) {
                saved_.remove(0);
            }
            saved_.add({.person = person});
            saved = &saved_[saved_.size() - 1];
        }
        saved->model = person.model();
        saved->garments.clear();
        for (const ClothesPiece &piece : worn) {
            if (!saved->garments.add(piece)) {
                break;
            }
        }
    }

    FixedList<ClothesJob, mostJobs> waiting_;
    FixedList<Undressed, mostSaved> saved_;
};

ClothesChange clothesChange;

void addToStrip(const Entity &entity) {
    if (entity.kind() == EntityKind::Person) {
        clothesChange.strip(entity.asPerson(), false);
    }
}

int32_t strippedGuards;

void addGuardToStrip(const Person &guard) {
    clothesChange.strip(guard, false);
    strippedGuards++;
}

void stripMe() {
    clothesChange.strip(Player::current());
}

void dressMe() {
    if (!clothesChange.dress(Player::current())) {
        showProblem("There are no clothes to put back.");
    }
}

void stripBodyguards() {
    strippedGuards = 0;
    eachGuard(addGuardToStrip);
    if (strippedGuards == 0) {
        showProblem("There are no bodyguards.");
    }
}

/* --- People nearby --------------------------------------------------------------------------- */

constinit NearbyPick pick(EntityKind::Person);

bool stripLoop;

void stripChosen() {
    pick.each(addToStrip);
}

void queueChosenForStripLoop() {
    const NearbyPick::Entities chosen = pick.chosen();
    for (const Entity &entity : chosen) {
        if (entity.kind() == EntityKind::Person) {
            clothesChange.strip(entity.asPerson(), false);
        }
    }
}

/* --- An animation on the people nearby ------------------------------------------------------- */

FixedList<Person, 32> twerkPeople;

constexpr Clip twerkClip = {.file = 0x2bab5202, .name = textKeyOf("base")};

void playTwerkLoaded();

ClipLoader twerkLoader(playTwerkLoaded);

void playTwerkLoaded() {
    for (const Person &person : twerkPeople) {
        if (person) {
            twerkClip.play(person, 0.25F, true);
        }
    }
}

void chooseTwerk() {
    twerkPeople.clear();
    const NearbyPick::Entities people = pick.chosen();
    for (const Entity &entity : people) {
        const Person person = entity.asPerson();
        if (person && person.isOut() && person.isAlive() && !person.vehicle() && !person.isAnimal()) {
            twerkPeople.add(person);
        }
    }
    if (twerkPeople.isEmpty()) {
        showProblem("There is nothing nearby to use this on.");
        return;
    }
    twerkLoader.load(twerkClip);
}

/* --- Pages ----------------------------------------------------------------------------------- */

constexpr Item playerItems[] = {
    Action("Naked", stripMe)
        .needs(needs<Clothes::needs>)
        .about("Takes off all your clothes; put them back with the row below"),
    Action("Put clothes back", dressMe)
        .needs(needs<Clothes::needs>)
        .about("Puts back the clothes you had on before Naked"),
};

constexpr Item bodyguardItems[] = {
    Action("Naked", stripBodyguards)
        .needs(needs<Clothes::needs>)
        .about("Takes off all clothes of every bodyguard you have"),
};

constexpr Item peopleItems[] = {
    nearbyPick::amountItem,
    nearbyPick::placeItem<pick>,
    nearbyPick::radiusItem,
    nearbyPick::who<pick>,
    Action("Naked", stripChosen)
        .needs(needs<nearbyPick::needed, Clothes::needs>)
        .about("Takes off all clothes of the marked person or of all nearby people"),
    Action("Strip", stripChosen)
        .needs(needs<nearbyPick::needed, Clothes::needs>)
        .about("Takes off all clothes of the marked person or of all nearby people"),
    Toggle("Strip (loop)", stripLoop)
        .onChange(queueChosenForStripLoop)
        .needs(needs<nearbyPick::needed, Clothes::needs>)
        .about("Strips them again and again, so they stay undressed"),
    Action("Twerk", chooseTwerk)
        .needs(needs<nearbyPick::needed, nearbyNeeds, clipNeeds>)
        .about("Plays the Twerk animation on the marked person or on all nearby people"),
};

const Page peoplePage = {
    .title = "People nearby",
    .items = peopleItems,
    .opened = [](const Page & /*page*/) { pick.open(); },
};

/* --- Animations ------------------------------------------------------------------------------ */

constexpr Item stopItem = Action("Stop animation", stopClip)
                              .needs(needs<natives::pedStopTasks>)
                              .about("Stops the dance and lets you move again");

constexpr Item peopleItem = Submenu("People nearby", peoplePage).icon(icons::person);

void openAnimations(const Page & /*page*/) {
    static Catalog catalog;
    catalog = {
        .groups = adultClipGroups,
        .choose = playClip,
        .needs = needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>,
        .above = &stopItem,
        .extra = {&peopleItem, 1},
    };
    catalog.open(adultAnimationsPage);
}

void frame() {
    clothesChange.frame();
    pick.update(peopleItems);
    twerkLoader.update();
    if (stripLoop && frameNumber() % 180 == 0) {
        queueChosenForStripLoop();
    }
}

void init() {
    clothesChange.forget();
    pick.forget();
    twerkPeople.clear();
    twerkLoader.cancel();
    stripLoop = false;
}

} // namespace

const Feature adultFeature = {.init = init, .frame = frame};

Page adultAnimationsPage = {.title = "Adult", .opened = openAnimations};
const Page playerAdultPage = {.title = "Adult", .items = playerItems};
const Page bodyguardAdultPage = {.title = "Adult (guards)", .items = bodyguardItems};
