#include "weapon/weapon.hpp"

#include "quick/quick.hpp"
#include "weapon/crosshair.hpp"

using namespace ol;

namespace {

bool infiniteAmmo;
bool noReload;

/* Also on in easy mode. */
bool hasInfiniteAmmo;
bool hasInfiniteClip;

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
    {hasInfiniteAmmo, [](const Entity &player, bool on) { menu::natives::pedInfiniteAmmo.call(player, on); }},
    {hasInfiniteClip, [](const Entity &player, bool on) { menu::natives::pedInfiniteClip.call(player, on); }},
    {carryAllGuns, applyCarryAll},
};

void frame() {
    hasInfiniteAmmo = infiniteAmmo || easyMode;
    hasInfiniteClip = noReload || easyMode;
    const Player player = Player::current();
    for (EntitySwitch &each : switches) {
        each.update(player);
    }
}

const Setting settings[] = {
    {"infinite_ammo", infiniteAmmo, false},
    {"no_reload", noReload, false},
    {"carry_every_gun", carryAllGuns, false},
};

constexpr Item items[] = {
    Submenu("Give weapon", givePage).icon(icons::gun),
    Submenu("Special weapons", variantsPage)
        .icon(icons::gun)
        .about("Weapons with a look of their own, such as those of the characters"),
    Submenu("Weapon Editor (held gun)", editorPage)
        .icon(icons::gunSwap)
        .about("Attachments, colours and finishes for the gun in your hand"),
    Submenu("Inventory", inventoryPage),
    Submenu("Aimbot", aimbotPage),
    Submenu("Bullets", bulletsPage),
    Submenu("Fun guns", funGunsPage),
    Submenu("Gun modes and aim", gunModesPage),
    Section("Ammo"),
    Toggle("Infinite ammo", infiniteAmmo)
        .needs(needs<menu::natives::pedInfiniteAmmo>)
        .about("Your ammo never gets less, but you still have to reload"),
    Toggle("No reload", noReload).needs(needs<menu::natives::pedInfiniteClip>).about("The clip never gets empty"),
    Action("Max ammo", fillHeldGun)
        .needs(needs<ammoNeeds>)
        .about("Fills the ammo and the clip of the weapon in your hand"),
    Action("Refill clip", refillClip)
        .needs(needs<ammoNeeds>)
        .about("Loads the gun in your hand without using your ammo"),
    Section("Crosshair"),
    Choice("Crosshair style", crosshair, crosshairNames)
        .needs(needs<crosshairNeeds>)
        .about("For the weapon in your hand; Game gives back its own"),
};

} // namespace

bool isPlayerShooting() {
    return (menu::natives::pedShooting.call<uint32_t>(Player::current()) & 1U) != 0;
}

Vec3 muzzle() {
    constexpr Vec3 shoulder = {.z = 0.5F}; /* above the middle of the player */
    return Player::current().position() + cameraForward().horizontal() + shoulder;
}

const Feature weaponFeature = {.settings = settings, .frame = frame};

const Page weaponPage = {.title = "Weapon Menu", .items = items};
