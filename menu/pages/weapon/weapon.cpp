#include "weapon/weapon.hpp"

#include "weapon/crosshair.hpp"

using namespace ol;

namespace {

bool infiniteAmmo;
bool noReload;

/* How many guns fit, small ones and large ones. */
void applyCarryAll(const Entity &entity, bool on) {
    constexpr uint32_t many = 64;
    static uint32_t normal[2];
    const InventoryData *all = entity.asPerson().inventory().data();
    if (!all) {
        return;
    }
    uintptr_t limit = reinterpret_cast<uintptr_t>(all) + menu::values::carryLimits.get();
    for (uint32_t &own : normal) {
        const auto now = memory::read<uint32_t>(limit);
        if (on && now != many) {
            own = now;
            memory::write<uint32_t>(limit, many);
        } else if (!on && own != 0) {
            memory::write<uint32_t>(limit, own);
        }
        limit += sizeof(uint32_t);
    }
}

EntitySwitch switches[] = {
    {infiniteAmmo, [](const Entity &player, bool on) { menu::natives::pedInfiniteAmmo.call(player, on); }},
    {noReload, [](const Entity &player, bool on) { menu::natives::pedInfiniteClip.call(player, on); }},
    {carryAllGuns, applyCarryAll},
};

void frame() {
    const Player player = Player::current();
    for (EntitySwitch &each : switches) {
        each.update(player);
    }
}

void fillHeldWeapon() {
    const Weapon weapon = Player::current().inventory().currentWeapon();
    if (weapon == Weapon::None) {
        showHelp("Hold a weapon first.");
    } else {
        fillAmmo(weapon);
    }
}

const Setting settings[] = {
    {"infinite_ammo", infiniteAmmo, false},
    {"no_reload", noReload, false},
    {"carry_every_gun", carryAllGuns, false},
};

constexpr Item items[] = {
    Submenu("Give weapon", givePage).icon(icons::gun),
    Submenu("Special weapons", variantsPage).icon(icons::gun),
    Submenu("Weapon Editor (held gun)", editorPage).icon(icons::gunSwap),
    Submenu("Inventory", inventoryPage),
    Submenu("Aimbot", aimbotPage),
    Submenu("Bullets", bulletsPage),
    Submenu("Fun guns", funGunsPage),
    Submenu("Gun modes and aim", gunModesPage),
    Section("Ammo"),
    Toggle("Infinite ammo", infiniteAmmo).needs(needs<menu::natives::pedInfiniteAmmo>),
    Toggle("No reload", noReload).needs(needs<menu::natives::pedInfiniteClip>),
    Action("Max ammo", fillHeldWeapon)
        .needs(needs<natives::pedCurrentWeapon, menu::natives::pedAmmoType, menu::natives::pedMaxAmmo,
                     menu::natives::pedSetAmmo>),
    Action("Refill clip", [] { menu::natives::pedRefillClip.call(Player::current()); })
        .needs(needs<menu::natives::pedRefillClip>),
    Section("Crosshair"),
    Choice("Crosshair style", crosshair, crosshairNames).needs(needs<crosshairNeeds>),
};

} // namespace

bool isPlayerShooting() {
    return (menu::natives::pedShooting.call<uint32_t>(Player::current()) & 1U) != 0;
}

Vec3 muzzle() {
    constexpr Vec3 shoulder = {.z = 0.5F}; /* above the middle of the player */
    return Player::current().position() + cameraForward().horizontal() + shoulder;
}

void fillAmmo(Weapon weapon) {
    static int32_t most;
    const Player player = Player::current();
    const auto type = menu::natives::pedAmmoType.call<uint32_t>(player, weapon);
    most = 0;
    menu::natives::pedMaxAmmo.call(player, &most, weapon);
    if (type != 0 && most > 0) {
        menu::natives::pedSetAmmo.call(player, type, most, 0);
    }
}

const Feature weaponFeature = {.settings = settings, .frame = frame};

const Page weaponPage = {.title = "Weapon Menu", .items = items};
