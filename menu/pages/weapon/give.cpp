#include "weapon/weapon.hpp"

#include "common/game_lists.hpp"
#include "weapon/carried.hpp"
#include "weapon/weapon_card.hpp"

using namespace ol;

namespace {

/* Gives the player weapons, one after the other, and puts others away when there is no room. */
class WeaponGiver {
  public:
    /* Gives one weapon and drops it right away, so that it lies there to be picked up. */
    void startDropping(Weapon weapon) {
        start({&weapon, 1});
        isForGround_ = true;
    }

    /* The ones to keep are not put away to make room. */
    void start(List<const Weapon> weapons, List<const Weapon> keep = {}) {
        reset();
        kept_.clear();
        for (const Weapon weapon : keep) {
            kept_.add(weapon);
        }
        for (const Weapon weapon : weapons) {
            queue_.add(weapon);
        }
    }

    void start(const WeaponVariant &variant, List<const Weapon> keep) {
        start({&variant.weapon, 1}, keep);
        variant_ = variant;
    }

    void update() {
        if (expected_ == Weapon::None) {
            if (!queue_.isEmpty()) {
                giveNext();
            }
            return;
        }
        constexpr uint32_t retryFrames = 10;
        constexpr uint32_t waitFrames = 240;
        const uint32_t waited = frameNumber() - askedAt_;
        if (isDropping_) {
            drop(waited);
        } else if (isReplacing_) {
            if (!inventory().hasWeapon(expected_)) {
                isReplacing_ = false;
                mustRetry_ = true;
            } else if (waited > waitFrames) {
                fail();
            }
        } else if (inventory().hasWeapon(expected_)) {
            fillAmmo(expected_);
            inventory().equip(expected_);
            if (isForGround_) {
                isDropping_ = true;
                askedAt_ = frameNumber();
            } else {
                finish();
            }
        } else if (waited > waitFrames) {
            fail();
        } else if (mustRetry_ && waited > 0 && waited % retryFrames == 0) {
            mustRetry_ = !add();
        }
    }

    void reset() {
        queue_.clear();
        finish();
    }

    [[nodiscard]] bool isBusy() const { return expected_ != Weapon::None || !queue_.isEmpty(); }

  private:
    static Inventory inventory() { return Player::current().inventory(); }

    void giveNext() {
        expected_ = queue_[0];
        queue_.remove(0);
        askedAt_ = frameNumber();
        mustRetry_ = false;
        if (!variant_ && expected_ == Weapon::HawkAndLittleMorgan) {
            variant_ = shopVariantOf(expected_); /* the one that the game gives by its name is invisible */
        }
        if (inventory().hasWeapon(expected_)) {
            if (isForGround_) {
                showProblem("You carry this one already. Drop it first.");
                finish();
            } else {
                replaceOwn();
            }
            return;
        }
        /* A melee weapon needs the room before it is given. */
        if (roomOf(expected_) == Room::Melee && makeRoom()) {
            mustRetry_ = true;
        } else if (!add()) {
            mustRetry_ = makeRoom();
            if (!mustRetry_) {
                fail();
            }
        }
    }

    [[nodiscard]] bool add() const {
        constexpr int32_t thrownAmount = 5;
        if (variant_) {
            return inventory().giveWeapon(variant_);
        }
        return inventory().giveWeapon(expected_, roomOf(expected_) == Room::Thrown ? thrownAmount : 0);
    }

    /* It has to be in the hands first, which takes a moment. */
    void drop(uint32_t waited) {
        constexpr uint32_t retryFrames = 30;
        constexpr uint32_t waitFrames = 180;
        const Player player = Player::current();
        if (!inventory().hasWeapon(expected_)) {
            showHelp("It lies on the ground.");
            finish();
        } else if (waited > waitFrames) {
            showProblem("You cannot drop it here, so you keep it.");
            finish();
        } else if (waited > 0 && waited % retryFrames == 0 && inventory().currentWeapon() == expected_) {
            menu::natives::pedDropWeapon.call(player, true, 0, 0, 0);
        }
    }

    void finish() {
        expected_ = Weapon::None;
        variant_ = {};
        isReplacing_ = false;
        isDropping_ = false;
        isForGround_ = false;
    }

    void fail() {
        showProblem("The game did not accept this weapon.");
        finish();
    }

    /* The player can have only one of each weapon, so an ordinary one makes room for a special one. */
    void replaceOwn() {
        if (!variant_) {
            return;
        }
        for (const CarriedWeapon &weapon : carriedWeapons()) {
            if (weapon.weapon == expected_ && weapon.putAway()) {
                isReplacing_ = true;
                return;
            }
        }
        fail();
    }

    /* Puts away a weapon that takes the same room. One that is not owned goes first, and the one in the hands last. */
    [[nodiscard]] bool makeRoom() const {
        const Room room = roomOf(expected_);
        if (room < Room::Melee) {
            return false;
        }
        const CarriedWeapons carried = carriedWeapons();
        const Weapon held = inventory().currentWeapon();
        const CarriedWeapon *best = nullptr;
        for (const CarriedWeapon &weapon : carried) {
            if (roomOf(weapon.weapon) != room || kept_.has(weapon.weapon)) {
                continue;
            }
            const bool isBetter = !best || (weapon.isOwned != best->isOwned ? best->isOwned : best->weapon == held);
            if (isBetter) {
                best = &weapon;
            }
        }
        return best && best->putAway();
    }

    FixedList<Weapon, 64> queue_;
    FixedList<Weapon, 64> kept_;
    Weapon expected_ = Weapon::None; /* the one to take in the hands once it arrives */
    WeaponVariant variant_;          /* or none for an ordinary one */
    uint32_t askedAt_ = 0;
    bool mustRetry_ = false;
    bool isReplacing_ = false; /* until the ordinary one is gone */
    bool isForGround_ = false;
    bool isDropping_ = false; /* it arrived, and must go again */
};

WeaponGiver giver;
LastUsed lastWeapons;

constexpr Setting settings[] = {
    {"last_weapons", lastWeapons.numbers()},
};

bool asPickup;
constexpr Item pickupItem = Toggle("Put it on the ground", asPickup)
                                .needs(needs<menu::natives::pedDropWeapon>)
                                .about("The weapon you choose falls on the ground; on foot only");

constexpr Item specialItems[] = {
    Submenu("Special weapons", variantsPage)
        .icon(icons::gun)
        .about("Weapons with a look of their own, such as those of the characters"),
};

void give(const CatalogEntry &entry) {
    const Weapon weapon = weaponOf(entry);
    lastWeapons.add(entry);
    if (!asPickup) {
        giver.start({&weapon, 1});
    } else if (Player::current().vehicle()) {
        showProblem("Get out of the vehicle first.");
    } else {
        giver.startDropping(weapon);
    }
}

void writeFacts(PictureFacts &out, const CatalogEntry &entry) {
    WeaponCard::of(weaponOf(entry)).write(out);
}

void openGroups(const Page & /*page*/) {
    static Catalog weapons;
    weapons = {
        .groups = weaponGroups(),
        .choose = give,
        .needs = needs<Inventory::weaponNeeds>,
        .above = &pickupItem,
        .extra = specialItems,
        .areNames = true,
        .lastUsed = &lastWeapons,
        .factsOf = writeFacts,
    };
    weapons.open(givePage);
}

} // namespace

void giveWeapons(List<const Weapon> weapons) {
    giver.start(weapons);
}

void giveMissingWeapons(List<const Weapon> weapons) {
    const CarriedWeapons carried = carriedWeapons();
    FixedList<Weapon, 64> missing;
    for (int32_t i = 0; i < weapons.size(); i++) {
        bool isThere = false;
        for (const CarriedWeapon &one : carried) {
            isThere = isThere || one.weapon == weapons[i];
        }
        const bool isLast = i == weapons.size() - 1;
        if (!isThere || (isLast && roomOf(weapons[i]) != Room::Thrown)) { /* thrown ones would become more */
            missing.add(weapons[i]);
        }
    }
    giver.start(missing, weapons);
}

void giveWeapon(const WeaponVariant &variant, List<const Weapon> keep) {
    giver.start(variant, keep);
}

bool isGivingWeapons() {
    return giver.isBusy();
}

const Feature giveFeature = {.settings = settings, .init = [] { giver.reset(); }, .frame = [] { giver.update(); }};

Page givePage = {.title = "Get a weapon", .opened = openGroups, .keepsRows = true};
