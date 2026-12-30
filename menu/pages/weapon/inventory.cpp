#include "weapon/weapon.hpp"

#include "weapon/carried.hpp"

using namespace ol;

namespace {

bool endlessParachutes;
bool isEmptying;
uint32_t loadout[64]; /* the weapons that were saved, and 0 for free places at the end */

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
    const List<uint32_t> places = loadout;
    for (int32_t i = 0; i < places.size(); i++) {
        places[i] = i < carried.size() ? static_cast<uint32_t>(carried[i]) : 0;
    }
    showHelp("Loadout saved.");
}

void restoreLoadout() {
    Loadout weapons;
    for (const uint32_t weapon : loadout) {
        if (infoOf(static_cast<Weapon>(weapon))) {
            weapons.add(static_cast<Weapon>(weapon));
        }
    }
    if (weapons.isEmpty()) {
        showProblem("Save a loadout first.");
    } else {
        giveMissingWeapons(weapons);
    }
}

void giveParachute() {
    if (!Player::current().inventory().giveItem(ItemId::Parachute)) {
        showProblem("You have no room for a parachute.");
    }
}

void frame() {
    constexpr uint32_t emptyFrames = 5; /* the game needs some time for each weapon */
    constexpr uint32_t checkFrames = 60;
    storing.update();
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
        .about("Remembers the weapons you carry, also after a restart; replaces the last ones"),
    Action("Restore loadout", restoreLoadout)
        .needs(needs<Inventory::weaponNeeds, carriedNeeds>)
        .about("Gives back the saved weapons that you do not have"),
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

const Feature inventoryFeature = {.settings = settings, .init = [] { storing.stop(); }, .frame = frame};

const Page inventoryPage = {.title = "My guns", .items = items};

const Rows parachuteRows = parachuteItems;
