#include "bodyguard/bodyguard.hpp"

#include "common/fixed_list.hpp"
#include "self/outfits.hpp"

using namespace ol;

namespace {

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

/* Dresses one guard after the other, as the clothes have to load. */
class Dresser {
  public:
    void start();
    void add(const Person &guard) { waiting_.add(guard); }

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
        guard_ = waiting_[0];
        waiting_.remove(0);
        if (!guard_) {
            return;
        }
        const uint32_t variant = randomVariant(guard_.model());
        if (variant == 0) {
            showHelp("There are no other clothes for this one.");
            return;
        }
        outfit_ = Outfit::startLoading(guard_.model(), variant);
        since_ = frameNumber();
    }

    FixedList<Person, 16> waiting_;
    Person guard_;
    Outfit outfit_;
    uint32_t since_ = 0;
};

Dresser dresser;

void Dresser::start() {
    waiting_.clear();
    eachGuard([](const Person &guard) { dresser.add(guard); });
    if (waiting_.isEmpty()) {
        showHelp("There are no bodyguards.");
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

    FixedList<Person, 16> guards_;
    Weapon weapon_ = Weapon::None;
    Step step_ = Step::None;
    uint32_t since_ = 0;
};

WeaponCopy weaponCopy;

void WeaponCopy::start() {
    forget();
    weapon_ = Player::current().inventory().currentWeapon();
    if (weapon_ == Weapon::None) {
        showHelp("Take a weapon in your hands first.");
        return;
    }
    eachGuard([](const Person &guard) { weaponCopy.guards_.add(guard); });
    for (const Person &guard : guards_) {
        if (!guard.isAnimal() && (guard.inventory().hasWeapon(weapon_) || guard.inventory().giveWeapon(weapon_))) {
            step_ = Step::Giving;
            since_ = frameNumber();
        }
    }
    if (step_ == Step::None) {
        showHelp("There is no bodyguard who can carry it.");
    }
}

constexpr Item items[] = {
    Action("Other clothes", [] { dresser.start(); }).needs(needs<outfitNeeds>),
    Action("Same weapon as mine", [] { weaponCopy.start(); }).needs(needs<Inventory::weaponNeeds, Gun::partNeeds>),
};

} // namespace

const Feature guardLooksFeature = {
    .init =
        [] {
            dresser.forget();
            weaponCopy.forget();
        },
    .frame =
        [] {
            dresser.update();
            weaponCopy.update();
        },
};

const Page guardLooksPage = {.title = "Clothes and guns", .items = items};
