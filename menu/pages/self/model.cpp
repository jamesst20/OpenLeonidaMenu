#include "self/model.hpp"

#include "adult/adult.hpp"
#include "common/outfit_queue.hpp"
#include "common/parts.hpp"
#include "common/people.hpp"
#include "common/saved_model.hpp"
#include "self/body_shape.hpp"
#include "self/body_sliders.hpp"
#include "self/known_body.hpp"
#include "self/others_dresser.hpp"
#include "self/outfits.hpp"
#include "self/self.hpp"
#include "self/story_role.hpp"
#include "self/wardrobe.hpp"
#include "weapon/carried.hpp"
#include "weapon/weapon.hpp"
#include "who/who.hpp"

using namespace ol;

namespace {

/* A model is worn like clothes, and moves with the bones of the player. Those of an animal or of the other sex do not
 * fit: eyes, teeth and belly bulge. So the player gets that whole body instead: see playAsWhole. */
constexpr int32_t modelGroups = peopleGroup::firstAnimals;

bool swapsBody; /* also for people whose model would fit */
bool keepWeapons;
bool keepAfterDeath;
bool keepForGood;

/* --- Weapons --------------------------------------------------------------------------------- */

/* Gives back what a new body does not have any more. */
class WeaponKeeper {
  public:
    void remember() {
        weapons_ = playerLoadout();
        changedAt_ = frameNumber();
    }

    void update() {
        constexpr uint32_t settleFrames = 60;
        if (weapons_.isEmpty() || frameNumber() - changedAt_ < settleFrames) {
            return;
        }
        giveMissingWeapons(weapons_);
        weapons_.clear();
    }

    void forget() { weapons_.clear(); }

  private:
    Loadout weapons_;
    uint32_t changedAt_ = 0;
};

WeaponKeeper weaponKeeper;

/* --- Changes --------------------------------------------------------------------------------- */

Outfit loading; /* empty when nothing loads */
Person wearer;  /* whom it is for */
uint32_t loadStart;
uint64_t ownModel; /* before the first change */

struct Look {
    uint64_t model = 0;
    uint32_t variant = 0;
};

Look wanted; /* what loads */
Look worn;   /* the last change, for wearing it again after a death */

/* Who each character plays as for good, or 0 as themselves. */
namespace chosen {

uint32_t models[characterCount * 2];
uint32_t variants[characterCount];

void put(int32_t character, const Look &look) {
    if (character != noCharacter) {
        const List<uint32_t> all = variants;
        putModel(models, character, look.model);
        all[character] = look.variant;
    }
}

Look at(int32_t character) {
    const List<const uint32_t> all = variants;
    return character == noCharacter ? Look() : Look{.model = modelAt(models, character), .variant = all[character]};
}

void clear() {
    for (int32_t character = 0; character < characterCount; character++) {
        put(character, {});
    }
}

} // namespace chosen

uint32_t changedAt; /* the last change by this page, or 0 */

/* Whether the player's own clothes go on again once their own body is back. */
bool isReturning;
Task dressing;

/* The game goes on calling the player by their own model in most other bodies. */
uint64_t visibleModel() {
    const uint64_t model = Player::current().model();
    return worn.model != 0 && model == ownModel && !isPlayingAsWhole() ? worn.model : model;
}

/* Whoever is in neither of the two known bodies is the other character, in their own. */
void noticeCharacter() {
    const uint64_t model = Player::current().model();
    if (worn.model == 0 || (model != ownModel && model != worn.model)) {
        ownModel = model;
        worn = {};
    }
}

KnownBody ownParts;

/* Clothes that the game put on the player's own body while they wear another model, such as from a shop or body armour.
 */
class NewClothes {
  public:
    void rememberOld() {
        old_ = garmentsNow();
        added_.clear();
    }

    void find() {
        added_.clear();
        for (const ClothesPiece &piece : garmentsNow()) {
            if (!old_.has(piece)) {
                added_.add(piece);
            }
        }
    }

    void forget() { added_.clear(); }

    [[nodiscard]] bool areThere() const { return !added_.isEmpty(); }

    void wear() {
        allowNewOutfit();
        Player::current().clothes().change({added_.begin(), added_.size()}, {});
        added_.clear();
    }

  private:
    static WornClothes garmentsNow() {
        static ClothesPiece room[mostClothesOnPerson];
        WornClothes all;
        for (const ClothesPiece &piece : Player::current().clothes().garments(room)) {
            all.add(piece);
        }
        return all;
    }

    WornClothes old_; /* of their own, when they put on the other model */
    WornClothes added_;
};

NewClothes newClothes;

/* Not as an animal. */
bool isPlayingAsPerson() {
    return isPlayingAsWhole() && !Player::current().isAnimal();
}

/* Returns false when it cannot start now. */
bool wear(uint64_t model, uint32_t variant) {
    if (isPlayingAsWhole() && Player::current().isAnimal()) {
        showProblem("You are an animal. Choose \"Back to my character\" first.");
        return false;
    }
    if (loading || isBodyLoading()) {
        showProblem("Wait for the last one to load.");
        return false;
    }
    wanted = {.model = model, .variant = variant};
    wearer = Player::current();
    isReturning = false;
    if (!isPlayingAsWhole()) {
        noticeCharacter();
    }
    loading = Outfit::startLoading(model, variant);
    loadStart = frameNumber();
    if (!loading) {
        showProblem("The game does not have this one.");
        return false;
    }
    return true;
}

void wearOnOwnBody() {
    const bool isNewBody = wanted.model != visibleModel();
    if (isNewBody && visibleModel() == ownModel) {
        rememberClothes();
        newClothes.rememberOld();
        ownParts.remember(Player::current());
    }
    wearer.wear(loading);
    worn = isReturning ? Look() : wanted;
    changedAt = frameNumber();
    dressing.cancel();
    if (isReturning) {
        chosen::put(characterOf(ownModel), {});
        dressing = Scheduler::later({.frames = 31}, wearRememberedClothes);
    } else if (newClothes.areThere()) {
        dressing = Scheduler::later({.frames = 31}, [] { newClothes.wear(); });
    }
}

void wearLoaded() {
    constexpr uint32_t mostLoadFrames = 300;
    if (!loading) {
        return;
    }
    if (Player::current() != wearer) {
        showProblem("You are somebody else now. Choose again.");
    } else if (loading.isLoaded()) {
        if (keepWeapons) {
            weaponKeeper.remember();
        }
        if (isPlayingAsWhole()) {
            wearer.wear(loading); /* what the own body wears stays as it is */
        } else {
            wearOnOwnBody();
        }
        allowNewOutfit();
    } else if (frameNumber() - loadStart < mostLoadFrames) {
        return;
    } else {
        showProblem("It did not load. Try again.");
    }
    loading.release();
    loading = {};
}

/* The list does not say the sex of most of the story. They share the body of Jason or Lucia, or have their own. */
bool needsWholeBody(uint64_t model) {
    const uint64_t own = characterModel();
    if (hasRole()) {
        return model != visibleModel();
    }
    const Sex sex = sexOf(model);
    const bool fits = sex != Sex::Unknown ? sex == sexOf(own) : haveSameBody(model, own);
    return model != own && (swapsBody || !fits) && areKnown(playAsWholeNeeds);
}

Task afterReturn; /* what waits until the player is in their own body */

void becomeWhole(uint64_t model, void (*before)() = nullptr) {
    if (loading || dressing || isBodyLoading()) {
        showProblem("Wait for the last one to load.");
    } else if (isRoleChanging()) {
        showProblem("Wait until your character is made.");
    } else if (playAsWhole(model, before)) {
        afterReturn.cancel();
    }
}

void bringBack();

/* The same as wear(), but in the right kind of body. */
void playAs(uint64_t model, uint32_t variant) {
    constexpr uint32_t returnFrames = 31;
    static Look next;
    const bool isAnimal = isPlayingAsWhole() && !isPlayingAsPerson();
    if (!isAnimal && hasRole() && model == characterModel()) {
        bringBack();
        return;
    }
    if (!isAnimal && needsWholeBody(model)) {
        becomeWhole(model, [] {
            if (keepWeapons) {
                weaponKeeper.remember();
            }
        });
        return;
    }
    afterReturn.cancel();
    if (!isPlayingAsPerson()) {
        wear(model, variant);
    } else if (const char *const reason = reasonToStay()) {
        showProblem(reason);
    } else if (loading || isBodyLoading()) {
        showProblem("Wait for the last one to load.");
    } else if (returnToOwnBody()) {
        next = {.model = model, .variant = variant};
        afterReturn = Scheduler::later({.frames = returnFrames}, [] { wear(next.model, next.variant); });
    }
}

void restore() {
    noticeCharacter();
    if (worn.model == 0) {
        chosen::put(playerCharacter(), {});
        showHelp("You are your own character.");
    } else if (wear(ownModel, 0)) {
        isReturning = worn.model != ownModel;
    }
}

/* From another body, or from another model. */
void bringBack() {
    constexpr uint32_t returnFrames = 31;
    afterReturn.cancel();
    if (hasRole()) {
        const int32_t character = characterOf(characterModel());
        if (endRole()) {
            chosen::put(character, {});
        }
        return;
    }
    if (!isInAnotherBody()) {
        restore();
        return;
    }
    const int32_t character = characterOf(characterModel());
    if (!returnToOwnBody()) {
        return;
    }
    chosen::put(character, {});
    if (isWearingAnother() && !isPlayerNew()) {
        afterReturn = Scheduler::later({.frames = returnFrames}, restore);
    }
}

bool hasDied;    /* until returnAfterDeath() has put the right body on */
uint64_t diedAs; /* the model of the made person that they were, or 0 */

/* The game may have left the player in the made body, or not. */
void returnFromMadeBody(uint64_t model) {
    const bool keeps = keepAfterDeath || keepForGood;
    if (isPlayingAsPerson() && !keeps) {
        bringBack();
    } else if (!isInAnotherBody() && keeps && !keepForGood) { /* for good, the ModelKeeper does it */
        playAs(model, 0);
    } else if (!isInAnotherBody() && !keeps && isWearingAnother()) {
        restore();
    }
}

/* The player is alive again, and died as somebody else. */
void returnFrom(uint64_t madeAs) {
    const bool keeps = keepAfterDeath || keepForGood;
    if (hasRole()) {
        if (!keeps && !reasonToKeepRole()) { /* a mission goes on with them */
            bringBack();
        }
    } else if (madeAs != 0) {
        returnFromMadeBody(madeAs);
    } else if (isInAnotherBody()) {
        return; /* what the own body wears can wait */
    } else if (!keeps && isWearingAnother()) {
        restore();
    } else if (keeps && Player::current().model() != worn.model) {
        wear(worn.model, worn.variant);
    }
}

/* The game leaves the player in the other body, but may change how it looks. */
void returnAfterDeath() {
    constexpr uint32_t settleFrames = 120;
    static uint32_t backAt;
    const Player player = Player::current();
    if (!player || (worn.model == 0 && diedAs == 0 && !isPlayingAsPerson() && !hasRole())) {
        hasDied = false;
        diedAs = 0;
        return;
    }
    if (!player.isAlive()) {
        if (!hasDied) {
            diedAs = isPlayingAsPerson() ? player.model() : 0;
        }
        hasDied = true;
        backAt = frameNumber();
    } else if (hasDied && frameNumber() - backAt > settleFrames && !loading && !isBodyLoading()) {
        if (diedAs != 0 && reasonToStay()) {
            return;
        }
        const uint64_t before = diedAs;
        hasDied = false;
        diedAs = 0;
        returnFrom(before);
    }
}

/* Puts the chosen model on again when the game makes the player anew, such as for a save or the other character. */
class ModelKeeper {
  public:
    void update() {
        const Player player = Player::current();
        noticeBody(player);
        if (!keepForGood) {
            chosen::clear();
            isWaiting_ = false;
            return;
        }
        if (isRoleChanging()) {
            isWaiting_ = false;
            return;
        }
        if (hasRole()) {
            chosen::put(characterOf(characterModel()), {.model = ownBody().model()});
            isWaiting_ = false;
            return;
        }
        if (isInAnotherBody()) {
            if (isPlayingAsPerson()) {
                chosen::put(characterOf(characterModel()), {.model = player.model()});
            }
        } else if (worn.model != 0 && !isNew_) {
            chosen::put(characterOf(ownModel), worn.model == ownModel ? Look() : worn);
        }
        if (!isWaiting_) {
            return;
        }
        if (loading || isBodyLoading() || !player || !player.isAlive() || player.vehicle()) {
            waitStart_ = frameNumber();
        } else if (frameNumber() - waitStart_ > settleFrames) {
            isWaiting_ = false;
            wearChosen();
        }
    }

    void reset() { *this = {}; }

    [[nodiscard]] bool isNew() const { return isNew_; }

  private:
    static constexpr uint32_t settleFrames = 300;

    struct Body {
        Handle handle;
        uintptr_t object = 0;

        friend bool operator==(const Body &a, const Body &b) = default;
    };

    /* A change by this page may give the player a new body as well, which has the right model already.
     * And somebody whom they took over keeps their looks. */
    void noticeBody(const Player &player) {
        constexpr uint32_t ownChangeFrames = 120;
        const Body now = {.handle = player.handle(), .object = player.object()};
        const bool isOwnChange = changedAt != 0 && frameNumber() - changedAt < ownChangeFrames;
        if (isInAnotherBody()) {
            waitStart_ = frameNumber();
            return; /* their own body is still the same one when they come back */
        }
        if (isOwnChange) {
            isNew_ = false;
            isWaiting_ = false;
        } else if (now != body_) {
            isNew_ = true;
            isWaiting_ = true;
            waitStart_ = frameNumber();
        }
        body_ = now;
    }

    static void wearChosen() {
        const Look look = chosen::at(playerCharacter());
        if (look.model != 0) {
            worn = {};
            playAs(look.model, look.variant);
        }
    }

    Body body_;
    bool isNew_ = false; /* the game made it, and nobody changed it since */
    bool isWaiting_ = false;
    uint32_t waitStart_ = 0;
};

ModelKeeper modelKeeper;

/* The game always dresses the player as their own character, such as in a shop, at a closet or on the way out of a
 * home. Puts the other model on again after that, with the new clothes, and keeps those for the way back. */
class DressKeeper {
  public:
    void update() {
        constexpr uint32_t framesBetween = 15;
        constexpr uint32_t settleFrames = 60;
        if (frameNumber() % framesBetween != 0) {
            return;
        }
        if (!isWearingAnother() || modelKeeper.isNew()) {
            wasAnother_ = false;
            return;
        }
        if (isBusy()) {
            dressedAt_ = frameNumber();
        } else if (!ownParts.isMostlyWornBy(Player::current())) {
            wasAnother_ = true;
            dressedAt_ = frameNumber();
        } else if (wasAnother_ && frameNumber() - dressedAt_ >= settleFrames) {
            wasAnother_ = false;
            putBackOn();
        }
    }

    void reset() { *this = {}; }

  private:
    static void putBackOn() {
        if (mayChangeClothesOf(worn.model)) {
            newClothes.find();
        }
        rememberClothes();
        if (!wear(worn.model, worn.variant)) {
            newClothes.forget();
        }
    }

    static bool isBusy() {
        const Player player = Player::current();
        return loading || isBodyLoading() || hasDied || isInAnotherBody() || !player || !player.isAlive() ||
               player.vehicle() ||
               (menu::natives::playerHasControl.isKnown() && !menu::natives::playerHasControl.call<bool>(0));
    }

    bool wasAnother_ = false; /* since the last change */
    uint32_t dressedAt_ = 0;
};

DressKeeper dressKeeper;

/* The player gets their own body back when they switch the whole bodies off. "Disable all mods" does not tell, so this
 * looks at the switch in every frame. */
class SwapSwitch {
  public:
    void update() {
        if (isRoleChanging()) {
            return; /* the player gets their own body back at its end */
        }
        const bool isOff = wasOn_ && !swapsBody;
        wasOn_ = swapsBody;
        if (isOff) {
            cancelBody();
        }
        isDue_ = (isDue_ || isOff) && !swapsBody && (isPlayingAsPerson() || hasRole());
        if (!isDue_) {
            return;
        }
        if (const char *const reason = hasRole() ? reasonToKeepRole() : reasonToStay(); !reason) {
            isDue_ = false;
            bringBack();
        } else if (isOff) {
            showProblem(reason);
        }
    }

    void reset() { *this = {}; }

  private:
    bool wasOn_ = false;
    bool isDue_ = false; /* as soon as they can */
};

SwapSwitch swapSwitch;

bool isStopping; /* for the next build of the menu */

void frame() {
    wearLoaded();
    weaponKeeper.update();
    returnAfterDeath();
    modelKeeper.update();
    dressKeeper.update();
    swapSwitch.update();
}

void reset() {
    isStopping = false;
    loading = {};
    ownModel = 0;
    worn = {};
    changedAt = 0;
    weaponKeeper.forget();
    modelKeeper.reset();
    dressKeeper.reset();
    swapSwitch.reset();
    ownParts.forget();
    newClothes.forget();
    hasDied = false;
    diedAs = 0;
    afterReturn = {};
}

void chooseRandom() {
    playAs(randomModel(peopleGroups[randomBelow(modelGroups)]), 0);
}

/* --- Model Changer --------------------------------------------------------------------------- */

LastUsed lastCharacters;

void choose(const CatalogEntry &entry) {
    lastCharacters.add(entry);
    if (isAnimalModel(entry.id)) {
        becomeWhole(entry.id);
    } else {
        playAs(entry.id, 0);
    }
}

void goBack() {
    const bool isCancelled = cancelBody();
    const char *const reason = isPlayingAsWhole() ? reasonToStay() : nullptr;
    if (reason) {
        showProblem(reason);
    } else if (isCancelled && !hasOtherModel()) {
        chosen::put(playerCharacter(), {});
        showHelp("The change is cancelled.");
    } else {
        bringBack();
    }
}

/* The next build of the menu does not know the player's own model and clothes. */
bool stop() {
    if (isRoleChanging() || hasRole()) {
        return false;
    }
    cancelBody();
    if (loading || afterReturn || dressing) {
        return false;
    }
    const bool isOther = isInAnotherBody() || (isWearingAnother() && !modelKeeper.isNew());
    if (isStopping || !isOther) {
        return true;
    }
    if (isPlayingAsWhole() && !Player::current().isAlive()) {
        return false; /* the game is still busy with their death */
    }
    isStopping = true;
    bringBack();
    return false;
}

extern Page modelsPage;

void openModels(const Page & /*page*/) {
    static Catalog models;
    models = {
        .groups = {peopleGroups.begin(), areKnown(playAsWholeNeeds) ? peopleGroups.size() : modelGroups},
        .choose = choose,
        .areNames = true,
        .lastUsed = &lastCharacters,
        .gameNameOf = guideNameOf,
    };
    models.open(modelsPage);
}

Page modelsPage = {.title = "Choose a character", .opened = openModels, .keepsRows = true};

/* --- Favourites ------------------------------------------------------------------------------ */

/* Models in the settings. The free places are at the end. */
namespace favourites {

constexpr int32_t most = 24;

uint32_t numbers[most * 2];

uint64_t at(int32_t place) {
    return modelAt(numbers, place);
}

void put(int32_t place, uint64_t model) {
    putModel(numbers, place, model);
}

int32_t size() {
    int32_t used = 0;
    while (used < most && at(used) != 0) {
        used++;
    }
    return used;
}

/* The place of a model, or the size when it is not there. */
int32_t find(uint64_t model) {
    int32_t place = 0;
    while (place < size() && at(place) != model) {
        place++;
    }
    return place;
}

/* Returns false when it is full. */
bool add(uint64_t model) {
    const int32_t place = size();
    if (place == most) {
        return false;
    }
    put(place, model);
    return true;
}

void remove(int32_t place) {
    const int32_t last = size() - 1;
    for (int32_t i = place; i < last; i++) {
        put(i, at(i + 1));
    }
    put(last, 0);
}

} // namespace favourites

void writeMyModel(TextWriter &out) {
    if (const char *const name = personName(visibleModel())) {
        out.append(name);
    }
}

const char *nameOfModel(uint64_t model) {
    for (const CatalogGroup &group : peopleGroups) {
        for (const CatalogEntry &entry : group.entries) {
            if (entry.id == model) {
                return entry.name;
            }
        }
    }
    return "Without a name";
}

void changeFavourite() {
    const uint64_t model = visibleModel();
    const int32_t place = favourites::find(model);
    if (place < favourites::size()) {
        favourites::remove(place);
        showHelp("It is not a favourite any more.");
    } else {
        if (favourites::add(model)) {
            showHelp("It is a favourite now.");
        } else {
            showProblem("There is no room for more favourites.");
        }
    }
}

extern Page favouritesPage;

void openFavourites(const Page & /*page*/) {
    static CatalogEntry entries[favourites::most];
    static CatalogGroup group;
    static Catalog catalog;
    const int32_t size = favourites::size();
    for (int32_t i = 0; i < size; i++) {
        entries[i] = {.name = nameOfModel(favourites::at(i)), .id = favourites::at(i)};
    }
    group.entries = {entries, size};
    catalog = {
        .groups = {&group, 1},
        .choose = choose,
        .areNames = true,
    };
    catalog.openGroup(favouritesPage, 0);
    if (size == 0) {
        showProblem("You have no favourite characters yet.");
    }
}

Page favouritesPage = {.title = "Favourite characters", .opened = openFavourites};

/* --- Game Ready Outfits ---------------------------------------------------------------------- */

extern Page outfitsPage;

uint64_t dressedModel;

void wearReadyMade(const CatalogEntry &entry) {
    const auto variant = static_cast<uint32_t>(entry.id);
    if (who::isPlayer()) {
        wear(dressedModel, variant);
        return;
    }
    bool isAnyDressed = false;
    for (const Person &person : who::others()) {
        isAnyDressed |= othersDresser.wear(person, variant);
    }
    if (!isAnyDressed) {
        showProblem("Nobody you chose has these clothes.");
    }
}

/* The ones that the model of the player has, or the everyday ones of the first of the others. */
void openOutfits(const Page & /*page*/) {
    static CatalogEntry variants[Catalog::mostEntries];
    static CatalogGroup group;
    static Catalog outfits;
    int32_t size = 0;
    const bool isAboutPlayer = who::isPlayer();
    dressedModel = isAboutPlayer ? visibleModel() : who::first().model();
    for (const OutfitName &outfit : outfitNames) {
        const bool isOffered = isAboutPlayer || isEverydayOutfit(outfit.name);
        if (isOffered && size < count(variants) && Outfit::exists(dressedModel, outfit.variant)) {
            variants[size++] = {.name = outfit.name, .id = outfit.variant};
        }
    }
    group.entries = {variants, size};
    outfits = {
        .groups = {&group, 1},
        .choose = wearReadyMade,
        .areNames = true,
    };
    outfits.openGroup(outfitsPage, 0);
}

Page outfitsPage = {.title = "Ready-made outfits", .opened = openOutfits};

/* --- The page -------------------------------------------------------------------------------- */

const Setting settings[] = {
    {"swap_body", swapsBody, false},
    {"favourite_models", favourites::numbers},
    {"last_characters", lastCharacters.numbers()},
    {"keep_weapons", keepWeapons, true},
    {"keep_model", keepAfterDeath, false},
    {"keep_model_for_good", keepForGood, false},
    {"chosen_models", chosen::models},
    {"chosen_variants", chosen::variants},
};

constexpr const OffsetId *modelNeeds = needs<outfitNeeds>;

constexpr Item bodyAndOutfitItems[] = {
    who::forPlayer(Submenu("Body shape", bodyShapePage).about("Fat, muscles and size of each part of the body")),
    who::forEverybody(Submenu("Ready-made outfits", outfitsPage)
                          .needs(modelNeeds)
                          .about("Complete outfits that the game has for this character")),
};

constexpr Item resetOutfitItems[] = {
    who::forPlayer(Action("Reset my outfit", [] { wear(visibleModel(), 0); })
                       .needs(modelNeeds)
                       .about("Puts on the first outfit of your character")),
};

constexpr Item modelItems[] = {
    Submenu("Choose a character", modelsPage)
        .foundBy("model ped swap")
        .shows(writeMyModel)
        .needs(modelNeeds)
        .about("Play as other people or animals. As an animal you cannot start missions"),
    Submenu("Favourite characters", favouritesPage)
        .foundBy("models")
        .needs(modelNeeds)
        .about("Those you added with the last row of this list"),
    Action("Random character", chooseRandom)
        .foundBy("model")
        .needs(modelNeeds)
        .about("Any person or animal of the game"),
    Action("Back to my character", goBack)
        .needs(modelNeeds)
        .about("Also gives back the clothes from before, and stops a body that still loads"),
    Action("Add or remove as favourite", changeFavourite).about("The character that you are now"),
};

constexpr Item modelOptionItems[] = {
    Toggle("Play missions as them", playsMissions)
        .needs(storyRoleNeeds)
        .about("The game makes your character anew as whoever you choose, so that missions start"),
    Toggle("Swap the whole body", swapsBody)
        .needs(playAsWholeNeeds)
        .about("Everybody has their own real body, also those whose looks fit yours"),
    Toggle("Keep my weapons in a new body", keepWeapons)
        .needs(needs<carriedNeeds, Inventory::weaponNeeds>)
        .about("Gives back the weapons that a new body does not have"),
    Toggle("Stay this character after death", keepAfterDeath)
        .foundBy("keep model")
        .needs(needs<outfitNeeds, natives::entityHealth>)
        .about("When this is off, you are your own character again after you die"),
    Toggle("Always play as this character", keepForGood)
        .foundBy("keep model")
        .needs(needs<outfitNeeds, natives::entityHealth, addresses::entityObject>)
        .about("You also get it back after loading a save; Jason and Lucia each have their own"),
};

} // namespace

bool isWearingAnother() {
    return worn.model != 0 && worn.model != ownModel;
}

uint64_t characterModel() {
    const uint64_t model = storyModelOf(ownBody());
    return worn.model != 0 && model == worn.model ? ownModel : model;
}

void forgetWornModel() {
    worn = {};
    ownModel = 0;
    ownParts.forget();
}

bool hasOtherModel() {
    return isWearingAnother() || isInAnotherBody() || hasRole();
}

bool isPlayerNew() {
    return modelKeeper.isNew() && !isInAnotherBody() && !hasRole();
}

const Feature modelFeature = {.settings = settings, .init = reset, .frame = frame, .stop = stop};

const Rows bodyAndOutfitRows = bodyAndOutfitItems;
const Rows resetOutfitRows = resetOutfitItems;
const Rows modelRows = modelItems;
const Rows modelOptionRows = modelOptionItems;
