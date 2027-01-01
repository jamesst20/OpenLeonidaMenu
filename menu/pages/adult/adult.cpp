#include "adult/adult.hpp"

#include "adult/naked_keep.hpp"
#include "adult/npc_actions.hpp"
#include "animations/animations.hpp"
#include "animations/clip.hpp"
#include "animations/clips.hpp"
#include "animations/paired.hpp"
#include "animations/people.hpp"
#include "bodyguard/bodyguard.hpp"
#include "common/fixed_list.hpp"
#include "misc/nearby_pick.hpp"
#include "self/body_sliders.hpp"
#include "self/wardrobe.hpp"
#include "stats/relationship.hpp"
#include "who/who.hpp"

using namespace ol;

namespace {

/* --- Clothes --------------------------------------------------------------------------------- */

constexpr int32_t mostGarments = 48; /* on one person */
constexpr int32_t mostJobs = 64;
constexpr int32_t mostSaved = 32;
constexpr int32_t mostLoopHistory = 64;

struct Undressed {
    Person person;
    uint64_t model = 0;
    FixedList<ClothesPiece, mostGarments> garments;
};

struct ClothesJob {
    Person person;
    bool dress = false;
    bool remember = false;
    bool inBatch = false;
};

bool hasGarments(const Person &person) {
    static ClothesPiece room[mostClothesOnPerson];
    return person.clothes().garments(room).size() > 0;
}

/* The game changes clothes one person at a time, and needs some frames for each. */
class ClothesChange {
  public:
    void beginBatch() {
        batchActive_ = true;
        batchPending_ = 0;
        batchSucceeded_ = 0;
    }

    void finishBatch() {
        if (batchActive_ && batchPending_ == 0) {
            batchActive_ = false;
            if (batchSucceeded_ == 0) {
                showProblem("No ped was stripped");
            }
        }
    }

    static bool isPresent(const Person &person) { return person && (person.isAlive() || person.isOut()); }

    void strip(const Person &person, bool remember = true, bool inBatch = false) {
        if (!isPresent(person) || person.isAnimal()) {
            return;
        }
        if (queue(person, false, remember, inBatch) && inBatch) {
            batchPending_++;
        }
    }

    void stripForLoop(const Person &person) {
        if (!person || !person.isAlive() || person.isAnimal() || wasLoopStripped(person) || !hasGarments(person)) {
            return;
        }
        rememberLoopStripped(person);
        queue(person, false, false, false);
    }

    void clearLoopHistory() { loopHistory_.clear(); }

    /* Returns false when there are no clothes saved for them. */
    bool dress(const Person &person) {
        if (!hasSavedFor(person)) {
            return false;
        }
        queue(person, true, false, false);
        return true;
    }

    void frame() {
        if (waiting_.isEmpty() || Clothes::isChanging()) {
            return;
        }
        const ClothesJob job = waiting_[0];
        waiting_.remove(0);
        if (!job.dress) {
            runStripJob(job);
        } else {
            runDressJob(job.person);
        }
    }

    void forget() {
        waiting_.clear();
        saved_.clear();
        loopHistory_.clear();
        batchActive_ = false;
        batchPending_ = 0;
        batchSucceeded_ = 0;
    }

  private:
    void runStripJob(const ClothesJob &job) {
        const Person person = job.person;
        bool stripped = false;
        if (isPresent(person)) {
            if (job.remember) {
                remember(person);
            }
            if (hasGarments(person)) {
                stripped = person.clothes().strip();
                if (stripped && job.remember) {
                    if (const Undressed *const saved = savedFor(person)) {
                        nakedKeep::markStripped(person, {saved->garments.begin(), saved->garments.size()});
                    }
                }
            }
        }
        if (job.inBatch) {
            batchSucceeded_ += stripped ? 1 : 0;
            batchPending_ -= batchPending_ > 0 ? 1 : 0;
            finishBatch();
        }
    }

    void runDressJob(const Person &person) const {
        if (!isPresent(person)) {
            return;
        }
        static ClothesPiece persistedRoom[nakedKeep::mostSavedGarments];
        List<const ClothesPiece> toWear;
        if (const Undressed *const saved = savedFor(person)) {
            toWear = {saved->garments.begin(), saved->garments.size()};
        } else if (const int32_t character = characterOf(person.model()); character != noCharacter) {
            const List<ClothesPiece> persisted = nakedKeep::savedGarmentsFor(character, persistedRoom);
            toWear = {persisted.begin(), persisted.size()};
        }
        if (toWear.size() > 0) {
            nakedKeep::markDressed(characterOf(person.model()));
            if (!person.clothes().change(toWear, {}, false)) {
                showProblem("The game did not accept these clothes.");
            }
        }
    }

    [[nodiscard]] bool hasSavedFor(const Person &person) const {
        if (savedFor(person)) {
            return true;
        }
        const int32_t character = characterOf(person.model());
        if (character == noCharacter) {
            return false;
        }
        static ClothesPiece room[nakedKeep::mostSavedGarments];
        return nakedKeep::savedGarmentsFor(character, room).size() > 0;
    }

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

    [[nodiscard]] bool wasLoopStripped(const Person &person) const { return loopHistory_.has(person); }

    void rememberLoopStripped(const Person &person) {
        if (loopHistory_.isFull()) {
            loopHistory_.remove(0);
        }
        loopHistory_.add(person);
    }

    bool queue(const Person &person, bool dress, bool remember, bool inBatch) {
        if (!person || person.isAnimal()) {
            return false;
        }
        for (const ClothesJob &job : waiting_) {
            if (job.person == person && job.dress == dress && job.remember == remember) {
                return false;
            }
        }
        return waiting_.add({.person = person, .dress = dress, .remember = remember, .inBatch = inBatch});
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
    FixedList<Person, mostLoopHistory> loopHistory_;
    bool batchActive_ = false;
    int32_t batchPending_ = 0;
    int32_t batchSucceeded_ = 0;
};

ClothesChange clothesChange;

void addToStrip(const Entity &entity) {
    adult::stripEntity(entity, true);
}

int32_t guardBatchCount;

void addGuardToStrip(const Person &guard) {
    clothesChange.strip(guard, true, true);
    guardBatchCount++;
}

int32_t dressedGuards;

void addGuardToDress(const Person &guard) {
    if (clothesChange.dress(guard)) {
        dressedGuards++;
    }
    guardBatchCount++;
}

void stripTargets() {
    if (who::isPlayer()) {
        clothesChange.beginBatch();
        clothesChange.strip(Player::current(), true, true);
        clothesChange.finishBatch();
        return;
    }
    const who::People people = who::others();
    if (people.isEmpty()) {
        showProblem("Nobody is chosen.");
        return;
    }
    clothesChange.beginBatch();
    for (const Person &person : people) {
        clothesChange.strip(person, true, true);
    }
    clothesChange.finishBatch();
}

void dressTargets() {
    if (who::isPlayer()) {
        if (!clothesChange.dress(Player::current())) {
            showProblem("There are no clothes to put back.");
        }
        return;
    }
    const who::People people = who::others();
    if (people.isEmpty()) {
        showProblem("Nobody is chosen.");
        return;
    }
    int32_t restored = 0;
    for (const Person &person : people) {
        if (clothesChange.dress(person)) {
            restored++;
        }
    }
    if (restored == 0) {
        showProblem("There are no clothes to put back.");
    }
}

void stripBodyguards() {
    guardBatchCount = 0;
    clothesChange.beginBatch();
    eachChosenGuard(addGuardToStrip);
    if (guardBatchCount == 0) {
        showNoChosenGuard();
        return;
    }
    clothesChange.finishBatch();
}

void dressBodyguards() {
    guardBatchCount = 0;
    dressedGuards = 0;
    eachChosenGuard(addGuardToDress);
    if (guardBatchCount == 0) {
        showNoChosenGuard();
    } else if (dressedGuards == 0) {
        showProblem("There are no clothes to put back.");
    }
}

/* --- People nearby --------------------------------------------------------------------------- */

constinit NearbyPick pick(EntityKind::Person);

bool stripLoop;

void stripChosen() {
    adult::beginStripBatch();
    pick.each(addToStrip);
    adult::finishStripBatch();
}

void dressChosen() {
    const NearbyPick::Entities chosen = pick.chosen();
    if (chosen.isEmpty()) {
        showProblem("There is nothing nearby to use this on.");
        return;
    }
    int32_t restored = 0;
    for (const Entity &entity : chosen) {
        if (adult::dressEntity(entity)) {
            restored++;
        }
    }
    if (restored == 0) {
        showProblem("There are no clothes to put back.");
    }
}

void queueChosenForStripLoop() {
    if (!stripLoop) {
        adult::clearLoopStripHistory();
        return;
    }
    const NearbyPick::Entities chosen = pick.chosen();
    for (const Entity &entity : chosen) {
        adult::stripEntityForLoop(entity);
    }
}

/* --- An animation on the people nearby ------------------------------------------------------- */

FixedList<Person, 32> twerkPeople;

constexpr Clip twerkClip = {.file = 0x2bab5202, .name = textKeyOf("base")};

void chooseTwerk() {
    twerkPeople.clear();
    const NearbyPick::Entities people = pick.chosen();
    for (const Entity &entity : people) {
        const Person person = entity.asPerson();
        if (person && animated::mayPlay(person)) {
            twerkPeople.add(person);
        }
    }
    if (twerkPeople.isEmpty()) {
        showProblem("There is nothing nearby to use this on.");
        return;
    }
    playClipOn(twerkClip, {twerkPeople.begin(), twerkPeople.size()});
}

void stopAdultAnimation() {
    stopClip();
    if (!twerkPeople.isEmpty()) {
        animated::stopThese({twerkPeople.begin(), twerkPeople.size()});
        twerkPeople.clear();
    }
}

/* --- Pages ----------------------------------------------------------------------------------- */

const Setting settings[] = {
    {"allow_partial_nudity", allowPartialNudity, false},
    {"naked_lucia_clothes", nakedKeep::savedLuciaClothes},
    {"naked_jason_clothes", nakedKeep::savedJasonClothes},
    {"naked_characters", nakedKeep::savedUndressed},
};

constexpr Item playerItems[] = {
    Action("Naked", stripTargets)
        .needs(needs<Clothes::needs>)
        .about("Takes off all clothes; put them back with the row below"),
    Action("Put clothes back", dressTargets)
        .needs(needs<Clothes::needs>)
        .about("Puts back the clothes worn before Naked"),
    Toggle("Allow partial nudity", allowPartialNudity)
        .about("Lets Clothes take off tops and bottoms without putting something else in their place"),
    who::forPlayer(Action("Intimacy ready", relationship::askIntimacyReady)
                       .icon(icons::heart)
                       .needs(needs<intimacyNeeds>)
                       .about("Clears story cooldowns, sobers both characters and sets a route home")),
    npcActionsItem,
};

constexpr Item bodyguardItems[] = {
    Action("Naked", stripBodyguards)
        .needs(needs<Clothes::needs>)
        .about("Takes off all clothes of the chosen bodyguards"),
    Action("Put clothes back", dressBodyguards)
        .needs(needs<Clothes::needs>)
        .about("Puts back the clothes the chosen bodyguards wore before Naked"),
};

constexpr Item peopleItems[] = {
    nearbyPick::amountItem,
    nearbyPick::placeItem<pick>,
    nearbyPick::radiusItem,
    nearbyPick::who<pick>,
    Action("Strip", stripChosen)
        .foundBy("naked")
        .needs(needs<nearbyPick::needed, Clothes::needs>)
        .about("Takes off all clothes of the marked person or of all nearby people"),
    Action("Put clothes back", dressChosen)
        .needs(needs<nearbyPick::needed, Clothes::needs>)
        .about("Puts back the clothes worn before Strip"),
    Toggle("Strip (loop)", stripLoop)
        .onChange(queueChosenForStripLoop)
        .needs(needs<nearbyPick::needed, Clothes::needs>)
        .about("Strips nearby people as they appear, without repeating already naked ones"),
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

constexpr Item stopItem = Action("Stop animation", stopAdultAnimation)
                              .needs(needs<natives::pedStopTasks>)
                              .about("Stops the dance and lets you move again");

constexpr Item peopleItem = Submenu("People nearby", peoplePage).icon(icons::person);
constexpr Item partnerItem = Submenu("With a partner", couplePairedPage)
                                 .icon(icons::heart)
                                 .about("Kiss, hug, hold close and dance with your partner or the nearest person");

void openAnimations(const Page & /*page*/) {
    static Item extraItems[4];
    static Catalog catalog;
    extraItems[0] = partnerItem;
    extraItems[1] = peopleItem;
    extraItems[2] = syncPartnerItem;
    extraItems[3] = favouriteClipItem;
    catalog = {
        .groups = adultClipGroups,
        .choose = playClip,
        .needs = needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>,
        .above = &stopItem,
        .extra = extraItems,
    };
    catalog.open(adultAnimationsPage);
}

void frame() {
    constexpr uint32_t loopFrames = 30;
    clothesChange.frame();
    nakedKeep::update();
    pick.update(peopleItems);
    if (stripLoop && frameNumber() % loopFrames == 0) {
        queueChosenForStripLoop();
    }
}

void init() {
    clothesChange.forget();
    nakedKeep::reset();
    pick.forget();
    twerkPeople.clear();
    stripLoop = false;
}

} // namespace

namespace adult {

void beginStripBatch() {
    clothesChange.beginBatch();
}

void stripEntity(const Entity &entity, bool remember) {
    if (entity.kind() == EntityKind::Person) {
        clothesChange.strip(entity.asPerson(), remember, true);
    }
}

void finishStripBatch() {
    clothesChange.finishBatch();
}

void stripEntityForLoop(const Entity &entity) {
    if (entity.kind() == EntityKind::Person) {
        clothesChange.stripForLoop(entity.asPerson());
    }
}

void clearLoopStripHistory() {
    clothesChange.clearLoopHistory();
}

bool dressEntity(const Entity &entity) {
    return entity.kind() == EntityKind::Person && clothesChange.dress(entity.asPerson());
}

} // namespace adult

const Feature adultFeature = {.settings = settings, .init = init, .frame = frame};

Page adultAnimationsPage = {.title = "Adult", .opened = openAnimations, .keepsRows = true};
const Page playerAdultPage = {.title = "Adult", .items = playerItems};
const Page bodyguardAdultPage = {.title = "Adult (guards)", .items = bodyguardItems};
