#include "bodyguard/bodyguard.hpp"

#include "bodyguard/formation.hpp"
#include "bodyguard/lookalike.hpp"
#include "common/entity_box.hpp"
#include "common/fixed_list.hpp"
#include "self/outfits.hpp"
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
void markChosen() {
    constexpr uint32_t color = 0xFFC83C;
    constexpr float line = 6.0F;
    for (const Person &guard : chosenGuards()) {
        ScreenBox box;
        if (findOnScreen(guard, box)) {
            drawOutline(box, color, line);
        }
    }
}

/* --- Clothes --------------------------------------------------------------------------------- */

/* Clothes for a scene of a mission end in "00" or in three digits. Somebody may be in their underwear there. */
constexpr bool isForMission(const char *name) {
    int32_t length = 0;
    int32_t digits = 0;
    for (; name[length] != '\0'; length++) {
        digits = name[length] >= '0' && name[length] <= '9' ? digits + 1 : 0;
    }
    return digits >= 3 || (digits == 2 && name[length - 2] == '0' && name[length - 1] == '0');
}
static_assert(isForMission("Breakfast Run 010") && isForMission("Advanced Skunk Apeonomics 00"));
static_assert(!isForMission("Outfit 02") && !isForMission("Accomplice"));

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
            if (size < most && !isForMission(name.name) && Outfit::exists(model, name.variant)) {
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

/* Dresses one guard after the other, as the clothes have to load. */
class Dresser {
  public:
    static constexpr uint32_t anyVariant = 0;

    /* Everybody who is chosen. */
    void start(uint32_t variant);

    /* One of the guards. Says nothing when the model has no other clothes, as animals. */
    void dress(const Person &guard) { waiting_.add({.guard = guard, .variant = anyVariant, .isQuiet = true}); }

    void update() {
        constexpr uint32_t mostFrames = 300;
        if (!outfit_) {
            startNext();
            return;
        }
        if (outfit_.isLoaded()) {
            if (guard_ && guard_.isAlive()) {
                guard_.wear(outfit_);
            }
        } else if (frameNumber() - since_ < mostFrames) {
            return;
        }
        outfit_.release();
        outfit_ = {};
    }

    void forget() { *this = {}; }

  private:
    struct Order {
        Person guard;
        uint32_t variant = anyVariant;
        bool isQuiet = false;
    };

    /* Any of the everyday clothes that the game has for a model, or 0. */
    static uint32_t randomVariant(uint64_t model) {
        uint32_t chosen = 0;
        int32_t found = 0;
        for (const OutfitName &name : outfitNames) {
            if (!isForMission(name.name) && Outfit::exists(model, name.variant) && randomBelow(++found) == 0) {
                chosen = name.variant;
            }
        }
        return chosen;
    }

    void startNext() {
        if (waiting_.isEmpty()) {
            return;
        }
        const Order order = waiting_[0];
        waiting_.remove(0);
        guard_ = order.guard;
        if (!guard_) {
            return;
        }
        const uint32_t variant = order.variant == anyVariant ? randomVariant(guard_.model()) : order.variant;
        if (variant == 0 || !Outfit::exists(guard_.model(), variant)) {
            if (!order.isQuiet) {
                showProblem("There are no other clothes for this one.");
            }
            return;
        }
        outfit_ = Outfit::startLoading(guard_.model(), variant);
        since_ = frameNumber();
    }

    FixedList<Order, FormationOrders::most> waiting_;
    Person guard_;
    Outfit outfit_;
    uint32_t since_ = 0;
};

Dresser dresser;

void Dresser::start(uint32_t variant) {
    waiting_.clear();
    for (const Person &guard : chosenGuards()) {
        waiting_.add({.guard = guard, .variant = variant});
    }
    if (waiting_.isEmpty()) {
        showNobody();
    }
}

void wearChosen() {
    if (outfits.variant() == 0) {
        showProblem("There are no other clothes for this one.");
    } else {
        dresser.start(outfits.variant());
    }
}

void dressLikeMe() {
    const People guards = chosenGuards();
    for (const Person &guard : guards) {
        if (!guard.isAnimal()) {
            dressLikePlayer(guard);
        }
    }
    if (guards.isEmpty()) {
        showNobody();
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
    .title = "Their Weapon Editor",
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

constexpr IntRange guardRange = {.min = 0, .max = FormationOrders::most, .step = 1, .initial = 0};

constexpr Item items[] = {
    Number("Guard (0 = all)", chosenGuard, guardRange)
        .onChange(listOutfits)
        .about("Who the rows below are about; a yellow box shows you"),
    Section("Clothes"),
    Choice("Outfit", outfits.chosen, outfits.names).onConfirm(wearChosen).needs(needs<outfitNeeds>),
    Action("Other clothes", [] { dresser.start(Dresser::anyVariant); })
        .needs(needs<outfitNeeds>)
        .about("Puts random clothes of their model on them"),
    Action("Look like me", dressLikeMe)
        .needs(needs<Lookalike::needs>)
        .about("Gives them your clothes and body; not for animals"),
    Section("Guns"),
    Submenu("Weapon Editor", gunsPage).icon(icons::gun).needs(needs<Inventory::weaponNeeds, Gun::partNeeds>),
    Action("Same weapon as mine", [] { weaponCopy.start(); })
        .needs(needs<Inventory::weaponNeeds, Gun::partNeeds>)
        .about("The one in your hand, with the same attachments"),
};

} // namespace

void dressRandomly(const Person &guard) {
    if (areKnown(needs<outfitNeeds>)) {
        dresser.dress(guard);
    }
}

const Feature guardLooksFeature = {
    .init =
        [] {
            dresser.forget();
            weaponCopy.forget();
        },
    .frame =
        [] {
            const Item *const selected = selectedItem();
            if (selected >= items && selected < items + count(items)) {
                markChosen();
            }
            dresser.update();
            weaponCopy.update();
        },
};

const Page guardLooksPage = {
    .title = "Clothes and guns",
    .items = items,
    .opened = [](const Page & /*page*/) { listOutfits(); },
};
