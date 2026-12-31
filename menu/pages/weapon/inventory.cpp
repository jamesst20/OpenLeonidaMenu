#include "weapon/weapon.hpp"

#include "weapon/carried.hpp"

using namespace ol;

namespace {

bool endlessParachutes;
bool isEmptying;
constexpr int32_t mostSaved = 64;
constexpr int32_t mostSavedParts = 24; /* of one gun */
constexpr int32_t partNumbers = 2;     /* the part and its slot */

uint32_t loadout[mostSaved];         /* the weapons that were saved, and 0 for free places at the end */
uint32_t loadoutVariants[mostSaved]; /* the special weapon that each of them was, or 0 */
/* What was on each gun: its attachments and its looks. */
uint32_t loadoutParts[mostSaved * mostSavedParts * partNumbers];

WeaponVariant variantRoom[mostWeaponVariants];

List<uint32_t> savedPartsOf(int32_t place) {
    const int32_t first = place * mostSavedParts * partNumbers;
    return {&loadoutParts[first], mostSavedParts * partNumbers};
}

WeaponVariant variantNow(Weapon weapon, List<const WeaponVariant> variants) {
    for (const CarriedWeapon &carried : carriedWeapons()) {
        if (carried.weapon == weapon) {
            if (const WeaponVariant variant = variantOf(carried, variants)) {
                return variant;
            }
        }
    }
    return {};
}

bool putNextAway() {
    const CarriedWeapons carried = carriedWeapons();
    return !carried.isEmpty() && carried[0].putAway();
}

/* Brings the player's own guns to where they are kept, such as those that Carry every gun left on them. The one in the
 * hands stays. */
class Storing {
  public:
    void start() {
        kept_ = Player::current().inventory().currentWeapon();
        stored_ = 0;
        triesLeft_ = 0;
        for (const CarriedWeapon &carried : carriedWeapons()) {
            triesLeft_ += isWanted(carried) ? 1 : 0;
        }
        if (triesLeft_ == 0) {
            showProblem("You carry no other guns of your own.");
        }
    }

    void update() {
        constexpr uint32_t framesBetween = 5; /* the game needs some time for each weapon */
        if (triesLeft_ == 0 || frameNumber() % framesBetween != 0) {
            return;
        }
        triesLeft_--;
        const bool isStored = storeNext();
        stored_ += isStored ? 1 : 0;
        if (!isStored || triesLeft_ == 0) {
            triesLeft_ = 0;
            if (stored_ > 0) {
                showHelp("Your other guns are in your storage.");
            } else {
                showProblem("The game did not accept it.");
            }
        }
    }

    void stop() { triesLeft_ = 0; }

  private:
    [[nodiscard]] bool isWanted(const CarriedWeapon &carried) const {
        return carried.isOwned && isGun(carried.weapon) && carried.weapon != kept_;
    }

    [[nodiscard]] bool storeNext() const {
        for (const CarriedWeapon &carried : carriedWeapons()) {
            if (isWanted(carried)) {
                return carried.putAway();
            }
        }
        return false;
    }

    Weapon kept_ = Weapon::None;
    int32_t triesLeft_ = 0;
    int32_t stored_ = 0;
};

Storing storing;

void equipNext() {
    const Inventory inventory = Player::current().inventory();
    const CarriedWeapons carried = carriedWeapons();
    const Weapon held = inventory.currentWeapon();
    if (carried.isEmpty()) {
        showProblem("You carry no weapon.");
        return;
    }
    int32_t next = 0;
    for (int32_t i = 0; i < carried.size(); i++) {
        if (carried[i].weapon == held) {
            next = (i + 1) % carried.size();
        }
    }
    inventory.equip(carried[next].weapon);
}

void saveLoadout() {
    const Loadout carried = playerLoadout();
    if (carried.isEmpty()) {
        showProblem("You carry no weapon.");
        return;
    }
    const List<const WeaponVariant> variants = weaponVariants(variantRoom);
    const Inventory inventory = Player::current().inventory();
    bool hasSpecial = false;
    for (int32_t i = 0; i < mostSaved; i++) {
        const List<uint32_t> parts = savedPartsOf(i);
        for (uint32_t &number : parts) {
            number = 0;
        }
        loadout[i] = i < carried.size() ? static_cast<uint32_t>(carried[i]) : 0;
        loadoutVariants[i] = i < carried.size() ? variantNow(carried[i], variants).id : 0;
        hasSpecial = hasSpecial || loadoutVariants[i] != 0;
        const Gun gun = inventory.gun(i < carried.size() ? carried[i] : Weapon::None);
        if (i >= carried.size() || !areKnown(needs<Gun::partNeeds>) || !gun) {
            continue;
        }
        WeaponPart room[mostPartsOnGun];
        int32_t used = 0;
        for (const WeaponPart &part : gun.parts(room)) {
            if (used < mostSavedParts) {
                parts[used * partNumbers] = part.id;
                parts[(used * partNumbers) + 1] = static_cast<uint32_t>(part.slot);
                used++;
            }
        }
    }
    showHelp(hasSpecial ? "Loadout saved, with your special weapons." : "Loadout saved.");
}

/* After the ordinary weapons: gives the special ones as what they were, and puts on each gun what was on it. One step
 * at a time, as the game needs a moment for each. */
class Restoring {
  public:
    void start() {
        phase_ = Phase::Special;
        place_ = 0;
        hasChanged_ = false;
    }

    void stop() { phase_ = Phase::Done; }

    void frame() {
        if (phase_ == Phase::Done || isGivingWeapons() || frameNumber() - lastChange_ < framesBetween) {
            return;
        }
        if (phase_ == Phase::Special) {
            giveNextSpecial();
        } else if (phase_ == Phase::Parts) {
            fitNext();
        } else {
            settle();
        }
    }

  private:
    enum class Phase : uint8_t { Done, Special, Parts, Settling };

    static Inventory inventory() { return Player::current().inventory(); }

    void giveNextSpecial() {
        const List<const WeaponVariant> variants = weaponVariants(variantRoom);
        for (; place_ < mostSaved; place_++) {
            const auto weapon = static_cast<Weapon>(loadout[place_]);
            for (const WeaponVariant &variant : variants) {
                if (variant.id == loadoutVariants[place_] && variant.weapon == weapon &&
                    variantNow(weapon, variants).id != variant.id) {
                    giveWeapon(variant);
                    hasChanged_ = true;
                    place_++;
                    return;
                }
            }
        }
        phase_ = areKnown(needs<Gun::partNeeds>) ? Phase::Parts : Phase::Settling;
        place_ = 0;
    }

    void fitNext() {
        for (; place_ < mostSaved; place_++) {
            const Gun gun = inventory().gun(static_cast<Weapon>(loadout[place_]));
            if (loadout[place_] == 0 || loadoutVariants[place_] != 0 || !gun) {
                continue; /* a special weapon is what it is */
            }
            WeaponPart missing[mostSavedParts];
            int32_t count = 0;
            const List<uint32_t> saved = savedPartsOf(place_);
            for (int32_t i = 0; i < mostSavedParts; i++) {
                const WeaponPart part = {.id = saved[i * partNumbers],
                                         .slot = static_cast<WeaponSlot>(saved[(i * partNumbers) + 1])};
                if (part && gun.partIn(part.slot) != part) {
                    missing[count++] = part;
                }
            }
            if (count > 0 && gun.fit({missing, count})) {
                hasChanged_ = true;
                lastChange_ = frameNumber();
                place_++;
                return;
            }
        }
        phase_ = Phase::Settling;
        settleFrom_ = frameNumber();
    }

    /* The game adds new parts unused. The weapon that was in the hands comes back there. */
    void settle() {
        constexpr uint32_t framesUntilThere = 60;
        if (!hasChanged_) {
            phase_ = Phase::Done;
            return;
        }
        Weapon last = Weapon::None;
        for (int32_t i = 0; i < mostSaved && loadout[i] != 0; i++) {
            last = static_cast<Weapon>(loadout[i]);
            if (const Gun gun = inventory().gun(last); areKnown(needs<Gun::partNeeds>) && gun) {
                gun.useParts();
            }
        }
        if (frameNumber() - settleFrom_ < framesUntilThere) {
            return;
        }
        if (inventory().hasWeapon(last) && inventory().currentWeapon() != last) {
            inventory().equip(last);
        }
        phase_ = Phase::Done;
    }

    static constexpr uint32_t framesBetween = 10;

    Phase phase_ = Phase::Done;
    int32_t place_ = 0;
    uint32_t lastChange_ = 0;
    uint32_t settleFrom_ = 0;
    bool hasChanged_ = false;
};

Restoring restoring;

/*
 * The player can carry only a few guns of a size. One that is not in the loadout, such as the pistol that the game
 * gave them, would leave no room for a saved one of that size. So it goes first: to the storage when it is theirs.
 */
Loadout wanted;
int32_t triesToMakeRoom;

bool isInTheWay(const CarriedWeapon &carried, const CarriedWeapons &all) {
    const Room room = roomOf(carried.weapon);
    if (room == Room::None || room == Room::Thrown) {
        return false;
    }
    bool isMissingOne = false; /* a saved one of this size */
    for (const Weapon weapon : wanted) {
        if (weapon == carried.weapon) {
            return false;
        }
        bool isCarried = false;
        for (const CarriedWeapon &other : all) {
            isCarried = isCarried || other.weapon == weapon;
        }
        isMissingOne = isMissingOne || (roomOf(weapon) == room && !isCarried);
    }
    return isMissingOne;
}

/* Returns whether it did so. The game needs some time for each. */
bool putNextInTheWayAway() {
    const CarriedWeapons carried = carriedWeapons();
    for (const CarriedWeapon &one : carried) {
        if (triesToMakeRoom > 0 && isInTheWay(one, carried)) {
            triesToMakeRoom--;
            return one.putAway();
        }
    }
    return false;
}

void giveWanted() {
    triesToMakeRoom = 0;
    giveMissingWeapons(wanted);
    restoring.start();
}

void restoreLoadout() {
    constexpr int32_t mostInTheWay = 8;
    wanted.clear();
    for (const uint32_t weapon : loadout) {
        if (infoOf(static_cast<Weapon>(weapon))) {
            wanted.add(static_cast<Weapon>(weapon));
        }
    }
    if (wanted.isEmpty()) {
        showProblem("Save a loadout first.");
        return;
    }
    triesToMakeRoom = mostInTheWay;
    if (!putNextInTheWayAway()) {
        giveWanted();
    }
}

void giveParachute() {
    if (!Player::current().inventory().giveItem(ItemId::Parachute)) {
        showProblem("You have no room for a parachute.");
    }
}

void frame() {
    restoring.frame();
    constexpr uint32_t emptyFrames = 5; /* the game needs some time for each weapon */
    constexpr uint32_t checkFrames = 60;
    storing.update();
    if (triesToMakeRoom > 0 && frameNumber() % emptyFrames == 0 && !putNextInTheWayAway()) {
        giveWanted();
    }
    if (isEmptying && frameNumber() % emptyFrames == 0) {
        isEmptying = putNextAway();
    }
    if (endlessParachutes && frameNumber() % checkFrames == 0) {
        const Inventory inventory = Player::current().inventory();
        if (inventory.amountOf(ItemId::Parachute) <= 0) {
            inventory.giveItem(ItemId::Parachute);
        }
    }
}

constexpr Setting settings[] = {
    {"endless_parachutes", endlessParachutes, false},
    {"loadout", loadout},
    {"loadout_special", loadoutVariants},
    {"loadout_parts", loadoutParts},
};

constexpr Item items[] = {
    Action("Remove all weapons", [] { isEmptying = true; })
        .needs(needs<carriedNeeds, menu::natives::inventoryPutAway, menu::natives::pedRemoveItem>)
        .about("Your own ones go to storage, the others are gone"),
    Section("Guns on you"),
    Toggle("Carry every gun", carryAllGuns)
        .needs(needs<addresses::inventoryOf, addresses::entityObject>)
        .about("No limit to how many guns you carry"),
    Action("Put my other guns in storage", [] { storing.start(); })
        .needs(needs<carriedNeeds, menu::natives::inventoryPutAway, natives::pedCurrentWeapon>)
        .about("All guns of your own, except the one in your hand"),
    Action("Next gun", equipNext)
        .needs(needs<carriedNeeds, natives::pedEquipWeapon>)
        .about("Takes the next one that you carry in your hand"),
    Section("Loadout"),
    Action("Save loadout", saveLoadout)
        .needs(needs<carriedNeeds, natives::pedCurrentWeapon>)
        .about("Remembers your weapons with what is on them, also after a restart; replaces the last ones"),
    Action("Restore loadout", restoreLoadout)
        .needs(needs<Inventory::weaponNeeds, carriedNeeds>)
        .about("Gives back the saved weapons with what was on them; a gun in their way goes to the storage"),
};

constexpr Item parachuteItems[] = {
    Action("Get a parachute", giveParachute)
        .foundBy("give")
        .needs(needs<Inventory::itemNeeds>)
        .about("Puts one in your inventory"),
    Toggle("Infinite parachutes", endlessParachutes)
        .needs(needs<Inventory::itemNeeds>)
        .about("You get a new one when you have none"),
};

} // namespace

bool carryAllGuns;

const Feature inventoryFeature = {.settings = settings,
                                  .init =
                                      [] {
                                          storing.stop();
                                          restoring.stop();
                                      },
                                  .frame = frame};

const Page inventoryPage = {.title = "My guns", .items = items};

const Rows parachuteRows = parachuteItems;
