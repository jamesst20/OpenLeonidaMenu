#include "weapon/weapon.hpp"

#include "common/game_lists.hpp"
#include "weapon/carried.hpp"

using namespace ol;

namespace {

/* Gives the player weapons, one after the other, and puts others away when there is no room. */
class WeaponGiver {
  public:
    void start(List<const Weapon> weapons) {
        reset();
        for (const Weapon weapon : weapons) {
            queue_.add(weapon);
        }
    }

    void start(const WeaponVariant &variant) {
        start({&variant.weapon, 1});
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
        if (isReplacing_) {
            if (!inventory().hasWeapon(expected_)) {
                isReplacing_ = false;
                mustRetry_ = true;
            } else if (waited > waitFrames) {
                fail();
            }
        } else if (inventory().hasWeapon(expected_)) {
            fillAmmo(expected_);
            inventory().equip(expected_);
            finish();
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

  private:
    static Inventory inventory() { return Player::current().inventory(); }

    void giveNext() {
        expected_ = queue_[0];
        queue_.remove(0);
        askedAt_ = frameNumber();
        mustRetry_ = false;
        if (inventory().hasWeapon(expected_)) {
            replaceOwn();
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

    void finish() {
        expected_ = Weapon::None;
        variant_ = {};
        isReplacing_ = false;
    }

    void fail() {
        showHelp("The game did not accept this weapon.");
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
            if (roomOf(weapon.weapon) != room) {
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
    Weapon expected_ = Weapon::None; /* the one to take in the hands once it arrives */
    WeaponVariant variant_;          /* or none for an ordinary one */
    uint32_t askedAt_ = 0;
    bool mustRetry_ = false;
    bool isReplacing_ = false; /* until the ordinary one is gone */
};

WeaponGiver giver;

void give(const CatalogEntry &entry) {
    const Weapon weapon = weaponOf(entry);
    giver.start({&weapon, 1});
}

void openGroups(const Page & /*page*/) {
    static Catalog weapons;
    weapons = {.groups = weaponGroups(), .choose = give, .needs = needs<Inventory::weaponNeeds>};
    weapons.open(givePage);
}

} // namespace

void giveWeapons(List<const Weapon> weapons) {
    giver.start(weapons);
}

void giveWeapon(const WeaponVariant &variant) {
    giver.start(variant);
}

const Feature giveFeature = {.init = [] { giver.reset(); }, .frame = [] { giver.update(); }};

Page givePage = {.title = "Give weapon", .opened = openGroups};
