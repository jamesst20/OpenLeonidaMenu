#include "self/model.hpp"

#include "adult/adult.hpp"
#include "common/parts.hpp"
#include "common/people.hpp"
#include "self/body_shape.hpp"
#include "self/body_sliders.hpp"
#include "self/outfits.hpp"
#include "self/self.hpp"
#include "self/wardrobe.hpp"
#include "weapon/carried.hpp"
#include "weapon/weapon.hpp"

using namespace ol;

namespace {

/* A model is worn like clothes, and moves with the bones of the player. Those of an animal or of the other sex do not
 * fit: eyes, teeth and belly bulge. So the player gets that whole body instead: see playAsWhole. */
constexpr int32_t modelGroups = peopleGroup::firstAnimals;

bool keepWeapons;
bool keepAfterDeath;
bool keepForGood;

/* The settings keep a model as the two halves of its hash. */
uint64_t modelAt(List<const uint32_t> numbers, int32_t place) {
    return (static_cast<uint64_t>(numbers[place * 2]) << 32U) | numbers[(place * 2) + 1];
}

void putModel(List<uint32_t> numbers, int32_t place, uint64_t model) {
    numbers[place * 2] = static_cast<uint32_t>(model >> 32U);
    numbers[(place * 2) + 1] = static_cast<uint32_t>(model);
}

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
    return worn.model != 0 && model == ownModel ? worn.model : model;
}

bool isWearingAnother() {
    return worn.model != 0 && worn.model != ownModel;
}

/* Whoever is in neither of the two known bodies is the other character, in their own. */
void noticeCharacter() {
    const uint64_t model = Player::current().model();
    if (worn.model == 0 || (model != ownModel && model != worn.model)) {
        ownModel = model;
        worn = {};
    }
}

/* Knows the own body by its parts, because the model of the player stays the same in most other bodies. */
class OwnBody {
  public:
    void remember() { parts_ = partsOfPlayer(); }

    /* Another body may share a few parts. */
    [[nodiscard]] bool isWorn() const {
        const PartList::Parts worn = partsOfPlayer();
        int32_t same = 0;
        for (const uint32_t part : worn) {
            same += parts_.has(part) ? 1 : 0;
        }
        return same * 2 > parts_.size();
    }

    void forget() { parts_.clear(); }

  private:
    static PartList::Parts partsOfPlayer() {
        if (!areKnown(needs<partListNeeds>)) {
            return {};
        }
        const PartList list = PartList::open();
        if (!list) {
            return {};
        }
        list.copyBody(Player::current());
        const PartList::Parts parts = list.parts();
        list.close();
        return parts;
    }

    PartList::Parts parts_;
};

OwnBody ownParts;

/* Returns false when it cannot start now. */
bool wear(uint64_t model, uint32_t variant) {
    if (isPlayingAsWhole() && Player::current().isAnimal()) {
        showHelp("You are an animal. Choose \"Back to my character\" first.");
        return false;
    }
    if (loading) {
        showHelp("Wait for the last one to load.");
        return false;
    }
    wanted = {.model = model, .variant = variant};
    isReturning = false;
    noticeCharacter();
    loading = Outfit::startLoading(model, variant);
    loadStart = frameNumber();
    if (!loading) {
        showHelp("The game does not have this one.");
        return false;
    }
    return true;
}

void wearLoaded() {
    constexpr uint32_t mostLoadFrames = 300;
    if (!loading) {
        return;
    }
    if (loading.isLoaded()) {
        const bool isNewBody = wanted.model != visibleModel();
        if (keepWeapons) {
            weaponKeeper.remember();
        }
        if (isNewBody && visibleModel() == ownModel) {
            rememberClothes();
            ownParts.remember();
        }
        Player::current().wear(loading);
        allowNewOutfit();
        worn = isReturning ? Look() : wanted;
        changedAt = frameNumber();
        dressing.cancel();
        if (isReturning) {
            chosen::put(characterOf(ownModel), {});
            dressing = Scheduler::later({.frames = 31}, wearRememberedClothes);
        }
    } else if (frameNumber() - loadStart < mostLoadFrames) {
        return;
    } else {
        showHelp("It did not load. Try again.");
    }
    loading.release();
    loading = {};
}

/* A whole body fits every model, so also one that may be of either sex, such as most of the story. */
bool needsWholeBody(uint64_t model) {
    const Sex sex = sexOf(model);
    return (sex == Sex::Unknown || sex != sexOf(ownBody().model())) && areKnown(playAsWholeNeeds);
}

Task afterReturn; /* what waits until the player is in their own body */

/* The same as wear(), but in the right kind of body. */
void playAs(uint64_t model, uint32_t variant) {
    constexpr uint32_t returnFrames = 31;
    static Look next;
    const bool isAnimal = isPlayingAsWhole() && Player::current().isAnimal();
    afterReturn.cancel();
    if (!isAnimal && needsWholeBody(model)) {
        playAsWhole(model, [] {
            if (keepWeapons) {
                weaponKeeper.remember();
            }
        });
    } else if (!isAnimal && isPlayingAsWhole()) {
        next = {.model = model, .variant = variant};
        returnToOwnBody();
        afterReturn = Scheduler::later({.frames = returnFrames}, [] { wear(next.model, next.variant); });
    } else {
        wear(model, variant);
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

bool hasDied; /* until returnAfterDeath() has put the right body on */

/* The game leaves the player in the other body, but may change how it looks. */
void returnAfterDeath() {
    constexpr uint32_t settleFrames = 120;
    static uint32_t backAt;
    const Player player = Player::current();
    if (worn.model == 0 || !player) {
        hasDied = false;
        return;
    }
    if (!player.isAlive()) {
        hasDied = true;
        backAt = frameNumber();
    } else if (hasDied && frameNumber() - backAt > settleFrames && !loading) {
        hasDied = false;
        if (!keepAfterDeath && !keepForGood) {
            if (worn.model != ownModel) {
                restore();
            }
        } else if (player.model() != worn.model) {
            wear(worn.model, worn.variant);
        }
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
        if (isInAnotherBody()) {
            if (isPlayingAsWhole() && !player.isAnimal()) {
                chosen::put(characterOf(ownBody().model()), {.model = player.model()});
            }
        } else if (worn.model != 0 && !isNew_) {
            chosen::put(characterOf(ownModel), worn.model == ownModel ? Look() : worn);
        }
        if (!isWaiting_) {
            return;
        }
        if (loading || !player || !player.isAlive() || player.vehicle()) {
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
 * home. Puts the other model on again after that, and keeps the new clothes for the way back. */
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
        } else if (!ownParts.isWorn()) {
            wasAnother_ = true;
            dressedAt_ = frameNumber();
        } else if (wasAnother_ && frameNumber() - dressedAt_ >= settleFrames) {
            wasAnother_ = false;
            rememberClothes();
            wear(worn.model, worn.variant);
        }
    }

    void reset() { *this = {}; }

  private:
    static bool isBusy() {
        const Player player = Player::current();
        return loading || hasDied || isInAnotherBody() || !player || !player.isAlive() || player.vehicle() ||
               (menu::natives::playerHasControl.isKnown() && !menu::natives::playerHasControl.call<bool>(0));
    }

    bool wasAnother_ = false; /* since the last change */
    uint32_t dressedAt_ = 0;
};

DressKeeper dressKeeper;

bool isStopping; /* for the next build of the menu */

void frame() {
    wearLoaded();
    weaponKeeper.update();
    returnAfterDeath();
    modelKeeper.update();
    dressKeeper.update();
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
    ownParts.forget();
    hasDied = false;
    afterReturn = {};
}

void chooseRandom() {
    playAs(randomModel(peopleGroups[randomBelow(modelGroups)]), 0);
}

/* --- Model Changer --------------------------------------------------------------------------- */

void choose(const CatalogEntry &entry) {
    if (isAnimalModel(entry.id)) {
        playAsWhole(entry.id);
    } else {
        playAs(entry.id, 0);
    }
}

void goBack() {
    constexpr uint32_t returnFrames = 31;
    afterReturn.cancel();
    if (!isInAnotherBody()) {
        restore();
        return;
    }
    const int32_t character = characterOf(ownBody().model());
    returnToOwnBody();
    chosen::put(character, {});
    if (isWearingAnother() && !modelKeeper.isNew()) {
        afterReturn = Scheduler::later({.frames = returnFrames}, restore);
    }
}

/* The next build of the menu does not know the player's own model and clothes. */
bool stop() {
    if (loading || afterReturn || dressing) {
        return false;
    }
    const bool isOther = isInAnotherBody() || (isWearingAnother() && !modelKeeper.isNew());
    if (isStopping || !isOther) {
        return true;
    }
    isStopping = true;
    goBack();
    return false;
}

extern Page modelsPage;

void openModels(const Page & /*page*/) {
    static Catalog models;
    models = {
        .groups = {peopleGroups.begin(), areKnown(playAsWholeNeeds) ? peopleGroups.size() : modelGroups},
        .choose = choose,
        .gameNameOf = guideNameOf,
    };
    models.open(modelsPage);
}

Page modelsPage = {.title = "Model Changer", .opened = openModels, .keepsRows = true};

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
        showHelp(favourites::add(model) ? "It is a favourite now." : "There is no room for more favourites.");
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
    };
    catalog.openGroup(favouritesPage, 0);
    if (size == 0) {
        showHelp("You have no favourite models yet.");
    }
}

Page favouritesPage = {.title = "Favourite models", .opened = openFavourites};

/* --- Game Ready Outfits ---------------------------------------------------------------------- */

extern Page outfitsPage;

uint64_t dressedModel;

/* The ones that the player's model has. */
void openOutfits(const Page & /*page*/) {
    static CatalogEntry variants[Catalog::mostEntries];
    static CatalogGroup group;
    static Catalog outfits;
    int32_t size = 0;
    dressedModel = visibleModel();
    for (const OutfitName &outfit : outfitNames) {
        if (size < count(variants) && Outfit::exists(dressedModel, outfit.variant)) {
            variants[size++] = {.name = outfit.name, .id = outfit.variant};
        }
    }
    group.entries = {variants, size};
    outfits = {
        .groups = {&group, 1},
        .choose = [](const CatalogEntry &entry) { wear(dressedModel, static_cast<uint32_t>(entry.id)); },
    };
    outfits.openGroup(outfitsPage, 0);
}

Page outfitsPage = {.title = "Game Ready Outfits", .opened = openOutfits};

/* --- The page -------------------------------------------------------------------------------- */

const Setting settings[] = {
    {"favourite_models", favourites::numbers}, {"keep_weapons", keepWeapons, true},
    {"keep_model", keepAfterDeath, false},     {"keep_model_for_good", keepForGood, false},
    {"chosen_models", chosen::models},         {"chosen_variants", chosen::variants},
};

constexpr const OffsetId *modelNeeds = needs<outfitNeeds>;

constexpr Item items[] = {
    Submenu("Wardrobe Menu", wardrobePage).icon(icons::people),
    Submenu("Game Ready Outfits", outfitsPage)
        .needs(modelNeeds)
        .about("Complete outfits that the game has for your model"),
    Action("Reset my outfit", [] { wear(visibleModel(), 0); })
        .needs(modelNeeds)
        .about("Puts on the first outfit of your model"),
    Submenu("Body shape", bodyShapePage),
    Submenu("Adult", playerAdultPage).icon(icons::person),
    Section("Character"),
    Submenu("Model Changer", modelsPage)
        .needs(modelNeeds)
        .about("Play as other people or animals; your own body may stay where it is"),
    Submenu("Favourite models", favouritesPage).needs(modelNeeds),
    Action("Add or remove my model as favourite", changeFavourite),
    Action("Random model", chooseRandom).needs(modelNeeds),
    Action("Back to my character", goBack)
        .needs(modelNeeds)
        .about("Also gives back the clothes you wore before the change"),
    Toggle("Keep my weapons in a new body", keepWeapons)
        .needs(needs<carriedNeeds, Inventory::weaponNeeds>)
        .about("Gives back the weapons that a new model does not have"),
    Toggle("Keep my model after death", keepAfterDeath)
        .needs(needs<outfitNeeds, natives::entityHealth>)
        .about("When this is off, you are your own character again after you die"),
    Toggle("Always play as the model I choose", keepForGood)
        .needs(needs<outfitNeeds, natives::entityHealth, addresses::entityObject>)
        .about("You also get it back after loading a save; each character has their own"),
};

} // namespace

bool hasOtherModel() {
    return isWearingAnother() || isInAnotherBody();
}

bool isPlayerNew() {
    return modelKeeper.isNew() && !isInAnotherBody();
}

const Feature modelFeature = {.settings = settings, .init = reset, .frame = frame, .stop = stop};

const Page modelPage = {.title = "Player Model Menu", .items = items};
