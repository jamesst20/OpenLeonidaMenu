#include "weapon/special_bullets.hpp"

#include "weapon/carried.hpp"
#include "weapon/weapon.hpp"

using namespace ol;

int32_t bulletType;
bool guidedRockets;

const char *const bulletTypeNames[] = {"Normal", "Rocket", "Stun", nullptr};

namespace {

struct SpecialBullet {
    Weapon weapon = Weapon::None;
    bool isExplosive = false;
};

/* Grenades, flares and spears are missing: the game gives them no model without the gun itself, so nothing flies. */
constexpr SpecialBullet specialBullets[] = {
    {.weapon = Weapon::HaunersHAT, .isExplosive = true},
    {.weapon = Weapon::CoilShocker},
};
static_assert(count(bulletTypeNames) == count(specialBullets) + 2, "one name for each bullet");

constexpr float reach = 300.0F; /* metres */

/* Another bullet next to the one of the gun. */
void fireSpecial(const SpecialBullet &bullet) {
    constexpr uint32_t framesBetween = 10;
    constexpr int32_t damage = 30;
    constexpr float leastDistance = 10.0F; /* for a blast */
    static uint32_t last;
    const Player player = Player::current();
    if (frameNumber() - last < framesBetween || player.vehicle() || !isPlayerShooting()) {
        return;
    }
    const Weapon held = player.inventory().currentWeapon();
    RayEnd end;
    if (held == bullet.weapon || !isGun(held) || !cameraRay(reach, end) ||
        (bullet.isExplosive && player.distanceTo(end.position) < leastDistance)) {
        return;
    }
    last = frameNumber();
    if (canFire(bullet.weapon)) {
        fireBullet(muzzle(), end.position, bullet.weapon, damage);
    } else {
        showProblem("The game has not loaded this bullet yet.");
    }
}

/* What the player shot or threw and is still flying. */
class PlayerProjectiles {
  public:
    static void each(void (*visit)(const Entity &projectile)) {
        constexpr uint32_t mostSlots = 1024;
        const uintptr_t source = memory::readPointer(menu::addresses::projectiles.get());
        const auto list = memory::read<Slots>(source);
        const auto player = memory::read<uint32_t>(Player::current().object() + values::entityId.get());
        for (uint32_t slot = 0; list.items && list.size <= mostSlots && slot < list.size; slot++) {
            const uintptr_t item = list.items + (static_cast<uintptr_t>(slot) * list.stride);
            if (isUsed(list, slot) && isFlying(item) && ownerOf(item) == player) {
                visitObject(item, visit);
            }
        }
    }

  private:
    struct Slots {
        uintptr_t items;
        uint32_t stride;
        uint32_t size;
        uint64_t unknown[2];
        uintptr_t flags;
    };

    static bool isUsed(const Slots &list, uint32_t slot) {
        constexpr uint32_t used = 0x1ffff;
        const uintptr_t flags = list.flags + (static_cast<uintptr_t>(slot) * sizeof(uint32_t));
        return (memory::read<uint32_t>(flags) & used) == used;
    }

    static bool isFlying(uintptr_t item) {
        constexpr uint8_t over = 0x20;
        return (memory::read<uint8_t>(item + menu::values::projectileState.get()) & over) == 0;
    }

    static uint32_t ownerOf(uintptr_t item) {
        return memory::read<uint32_t>(item + menu::values::projectileOwner.get());
    }

    static void visitObject(uintptr_t item, void (*visit)(const Entity &projectile)) {
        constexpr uintptr_t marks = 0xf; /* the game keeps some in the lowest bits */
        const auto object = memory::read<uintptr_t>(item + menu::values::projectileObject.get()) & ~marks;
        if (memory::read<EntityKind>(object + values::entityKind.get()) == EntityKind::Object) {
            visit(Entity::of(object));
        }
    }
};

/* Towards a place far away that the camera looks at, so that turning the camera steers. */
void steer(const Entity &rocket) {
    constexpr float speed = 45.0F; /* metres per second */
    const Vec3 target = cameraPosition() + (cameraForward() * reach);
    rocket.setVelocity((target - rocket.position()).normalized() * speed);
}

bool firesRockets() {
    return Player::current().inventory().currentWeapon() == Weapon::HaunersHAT ||
           (bulletType != 0 && specialBullets[bulletType - 1].weapon == Weapon::HaunersHAT);
}

void frame() {
    if (bulletType != 0) {
        fireSpecial(specialBullets[bulletType - 1]);
    }
    if (guidedRockets && firesRockets()) {
        PlayerProjectiles::each(steer);
    }
}

const Setting settings[] = {
    {"special_bullet", bulletType, bulletTypeNames, 0},
    {"guided_rockets", guidedRockets, false},
};

} // namespace

const Feature specialBulletsFeature = {.settings = settings, .frame = frame};
