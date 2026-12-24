#include "weapon/weapon.hpp"

using namespace ol;

/* The game counts the rounds in the clip as part of the ammo that somebody has. */

namespace {

/* A gun in somebody's hands. */
struct HeldGun {
    struct Clip {
        uint8_t unknown1[0xc];
        int32_t rounds;
        uint8_t unknown2[4];
    };

    uint8_t unknown1[0x328];
    const Clip *clips;
    uint16_t clipCount;
    uint8_t unknown2[6];
    uint32_t currentClip;
    uint8_t unknown3[0xe54];
    int32_t clipSize;

    [[nodiscard]] int32_t missingRounds() const {
        const int32_t rounds = clips && currentClip < clipCount ? clips[currentClip].rounds : clipSize;
        return clamp(clipSize - rounds, 0, clipSize);
    }
};

static_assert(sizeof(HeldGun::Clip) == 0x14, "the clips must match the game");
static_assert(offsetof(HeldGun, clips) == 0x328, "the gun must match the game");
static_assert(offsetof(HeldGun, currentClip) == 0x338, "the gun must match the game");
static_assert(offsetof(HeldGun, clipSize) == 0x1190, "the gun must match the game");

const HeldGun *heldGun(const Person &person) {
    auto *const find = menu::addresses::heldGun.function<const HeldGun *(uint32_t number)>();
    const uintptr_t object = person.object();
    return find && object ? find(memory::read<uint32_t>(object + ol::values::entityId.get())) : nullptr;
}

uint32_t ammoTypeOf(const Person &person, Weapon weapon) {
    return menu::natives::pedAmmoType.call<uint32_t>(person, weapon);
}

int32_t mostAmmo(const Person &person, Weapon weapon) {
    static int32_t most;
    most = 0;
    menu::natives::pedMaxAmmo.call(person, &most, weapon);
    return most;
}

void setAmmo(const Person &person, uint32_t type, int32_t amount) {
    if (type != 0 && amount > 0) {
        menu::natives::pedSetAmmo.call(person, type, amount, 0);
    }
}

/* Loads from the ammo that was just added, which the gun only knows some frames later. */
void loadSoon() {
    Scheduler::later({.frames = 10}, [] { menu::natives::pedRefillClip.call(Player::current()); });
}

} // namespace

void fillAmmo(Weapon weapon) {
    const Player player = Player::current();
    setAmmo(player, ammoTypeOf(player, weapon), mostAmmo(player, weapon));
}

void fillHeldGun() {
    const Player player = Player::current();
    const Weapon weapon = player.inventory().currentWeapon();
    if (weapon == Weapon::None) {
        showHelp("Hold a weapon first.");
        return;
    }
    const HeldGun *gun = heldGun(player);
    const int32_t clipSize = gun ? gun->clipSize : 0;
    setAmmo(player, ammoTypeOf(player, weapon), mostAmmo(player, weapon) + clipSize);
    loadSoon();
}

void refillClip() {
    const Player player = Player::current();
    const Inventory inventory = player.inventory();
    const HeldGun *gun = heldGun(player);
    if (gun && gun->missingRounds() > 0) {
        const uint32_t type = ammoTypeOf(player, inventory.currentWeapon());
        setAmmo(player, type, inventory.amountOf(static_cast<ItemId>(type)) + gun->missingRounds());
        loadSoon();
    }
}
