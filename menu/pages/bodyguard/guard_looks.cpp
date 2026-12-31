#include "bodyguard/bodyguard.hpp"

#include "bodyguard/formation.hpp"
#include "bodyguard/lookalike.hpp"
#include "common/arrow.hpp"
#include "common/outfit_queue.hpp"
#include "self/outfits.hpp"
#include "self/wardrobe.hpp"
#include "weapon/weapon.hpp"

using namespace ol;

namespace {

/* --- Who it is about -------------------------------------------------------------------------- */

using People = FixedList<Person, FormationOrders::most>;

int32_t chosenGuard; /* 0 for all of them */

People chosenGuards() {
    static People all;
    all.clear();
    eachGuard([](const Person &guard) { all.add(guard); });
    if (chosenGuard == 0) {
        return all;
    }
    People one;
    if (chosenGuard <= all.size()) {
        one.add(all[chosenGuard - 1]);
    }
    return one;
}

void showNobody() {
    showProblem(chosenGuard == 0 ? "There are no bodyguards." : "There is no bodyguard with this number.");
}

/* Shows in the world who it is. */
void pointAtChosen() {
    for (const Person &guard : chosenGuards()) {
        showArrow(guard);
    }
}

/* --- Clothes --------------------------------------------------------------------------------- */

/* The everyday clothes that the game has for a model. */
struct OutfitList {
    static constexpr int32_t most = 64;

    int32_t chosen = 0;
    const char *names[most + 1] = {"None"};
    uint32_t variants[most] = {}; /* 0 when there are none */

    void collect(uint64_t model) {
        *this = {};
        int32_t size = 0;
        for (const OutfitName &name : outfitNames) {
            if (size < most && isEverydayOutfit(name.name) && Outfit::exists(model, name.variant)) {
                names[size] = name.name;
                variants[size++] = name.variant;
            }
        }
    }

    [[nodiscard]] uint32_t variant() const { return variants[chosen]; }
};

OutfitList outfits;

/* The clothes of the first one count for all of them. */
void listOutfits() {
    const People guards = chosenGuards();
    outfits.collect(guards.isEmpty() ? 0 : guards[0].model());
}

OutfitQueue queue;

/* Everybody who is chosen. */
void dressChosen(uint32_t variant) {
    queue.clear();
    const People guards = chosenGuards();
    for (const Person &guard : guards) {
        queue.add(guard, variant);
    }
    if (guards.isEmpty()) {
        showNobody();
    }
}

void wearChosen() {
    if (outfits.variant() == 0) {
        showProblem("There are no other clothes for this one.");
    } else {
        dressChosen(outfits.variant());
    }
}

void dressLikeMe() {
    const People guards = chosenGuards();
    if (guards.isEmpty()) {
        showNobody();
    } else {
        makeLookLikePlayer({guards.begin(), guards.size()});
    }
}

/* --- Guns ------------------------------------------------------------------------------------ */

/* Gives the guards the weapon that the player holds. Its parts can go on only once it has arrived, and the game adds
 * them unused. */
class WeaponCopy {
  public:
    void start();

    void update() {
        constexpr uint32_t arrivalFrames = 30;
        if (step_ == Step::None || frameNumber() - since_ <= arrivalFrames) {
            return;
        }
        if (step_ == Step::Giving) {
            eachArmed(equip);
            step_ = Step::Fitting;
            since_ = frameNumber();
        } else {
            eachArmed([](const Person &guard, Weapon weapon) { guard.inventory().gun(weapon).useParts(); });
            step_ = Step::None;
        }
    }

    void forget() { *this = {}; }

  private:
    enum class Step : uint8_t { None, Giving, Fitting };

    void eachArmed(void (*visit)(const Person &guard, Weapon weapon)) const {
        for (const Person &guard : guards_) {
            if (guard && guard.isAlive() && guard.inventory().hasWeapon(weapon_)) {
                visit(guard, weapon_);
            }
        }
    }

    static void equip(const Person &guard, Weapon weapon) {
        static WeaponPart room[mostPartsOnGun];
        guard.inventory().equip(weapon);
        const Gun gun = guard.inventory().gun(weapon);
        const List<WeaponPart> parts = Player::current().inventory().gun(weapon).parts(room);
        if (gun && parts.size() > 0) {
            gun.fit(List<const WeaponPart>(parts.begin(), parts.size()));
        }
    }

    People guards_;
    Weapon weapon_ = Weapon::None;
    Step step_ = Step::None;
    uint32_t since_ = 0;
};

WeaponCopy weaponCopy;

void WeaponCopy::start() {
    forget();
    weapon_ = Player::current().inventory().currentWeapon();
    if (weapon_ == Weapon::None) {
        showProblem("Take a weapon in your hands first.");
        return;
    }
    guards_ = chosenGuards();
    for (const Person &guard : guards_) {
        if (!guard.isAnimal() && (guard.inventory().hasWeapon(weapon_) || guard.inventory().giveWeapon(weapon_))) {
            step_ = Step::Giving;
            since_ = frameNumber();
        }
    }
    if (step_ == Step::None) {
        showProblem("There is no bodyguard who can carry it.");
    }
}

/* --- Weapon Editor ----------------------------------------------------------------------------- */

/* What they hold, or else what they were given. */
int32_t collectGuns(List<OwnedGun> room) {
    int32_t used = 0;
    for (const Person &guard : chosenGuards()) {
        const Inventory inventory = guard.inventory();
        const Weapon held = inventory.currentWeapon();
        const Weapon weapon = inventory.gun(held) ? held : guardWeapon();
        if (used < room.size() && inventory.gun(weapon)) {
            room[used++] = {.owner = guard, .weapon = weapon};
        }
    }
    return used;
}

constexpr Item noGun[] = {Info("Give your bodyguards a gun first", nullptr)};

Page gunsPage = {
    .title = "Their weapon",
    .items = noGun,
    .opened =
        [](const Page & /*page*/) {
            OwnedGun first[1];
            if (collectGuns(first) == 0) {
                gunsPage.items = noGun;
            } else {
                editGuns(gunsPage, collectGuns);
            }
        },
};

/* --- The page -------------------------------------------------------------------------------- */

IntRange guardRange = {.min = 0, .max = 0, .step = 1, .initial = 0}; /* to the last one there is */

void updateRange() {
    guardRange.max = guardCount();
    chosenGuard = clamp(chosenGuard, 0, guardRange.max);
}

void writeChosenGuard(TextWriter &out, const Item & /*item*/) {
    if (chosenGuard == 0) {
        out.write("All");
    } else {
        out.write("{1} of {2}", chosenGuard, guardRange.max);
    }
}

constexpr Item guardLookItems[] = {
    Number("Which guard", chosenGuard, guardRange)
        .shows(writeChosenGuard)
        .onChange(listOutfits)
        .about("All of them, or one: the rows below are about who has the arrow"),
    Choice("Outfit", outfits.chosen, outfits.names)
        .onConfirm(wearChosen)
        .needs(needs<outfitNeeds>)
        .about("Cross puts it on them"),
    Action("Random clothes", [] { dressChosen(OutfitQueue::anyVariant); })
        .needs(needs<outfitNeeds>)
        .about("Puts any of the clothes of their character on them"),
    Choice("Look like me", likeness, likenessNames)
        .withoutPosition()
        .onConfirm(dressLikeMe)
        .needs(needs<Clothes::needs, Lookalike::needs>)
        .about("Cross applies it; clothes alone only fit people of the same sex as you"),
    Action("Same weapon as mine", [] { weaponCopy.start(); })
        .needs(needs<Inventory::weaponNeeds, Gun::partNeeds>)
        .about("The one in your hand, with the same attachments"),
    Submenu("Customize their weapon", gunsPage)
        .icon(icons::gun)
        .needs(needs<Inventory::weaponNeeds, Gun::partNeeds>)
        .about("Attachments, camo and colours for the guns they carry"),
};

} // namespace

void dressRandomly(const Person &guard) {
    if (areKnown(needs<outfitNeeds>)) {
        queue.add(guard, OutfitQueue::anyVariant, true);
    }
}

const Rows guardLookRows = guardLookItems;

void listOutfits(const Page & /*page*/) {
    listOutfits();
}

void eachChosenGuard(void (*visit)(const Person &guard)) {
    for (const Person &guard : chosenGuards()) {
        visit(guard);
    }
}

void showNoChosenGuard() {
    showNobody();
}

const Feature guardLooksFeature = {
    .init =
        [] {
            queue.forget();
            weaponCopy.forget();
        },
    .frame =
        [] {
            updateRange();
            const Item *const selected = selectedItem();
            if (selected && isOneOf(*selected, guardLookRows)) {
                pointAtChosen();
            }
            queue.update();
            weaponCopy.update();
        },
};
