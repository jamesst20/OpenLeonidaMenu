#include "tree/tree.hpp"

#include "weapon/weapon.hpp"

using namespace ol;

namespace {

constexpr Part aimParts[] = {
    steadyAimRows,
    aimModeRows,
    crosshairRows,
    invisibleWeaponRows,
};
Page aimPage = {.title = "Aim & sight"};

constexpr Part bulletsParts[] = {
    bulletRows, moreBulletRows, Section("Effects"), impactRows, quietExplosionRows,
};
Page bulletsPage = {.title = "Bullets & damage"};

constexpr Part funGunsParts[] = {
    gunModeRows,
    shootThingsRows,
    Section("Gravity gun"),
    gravityGunRows,
};
Page funGunsPage = {.title = "Fun guns"};

constexpr Part punchesParts[] = {
    punchRows,
};
Page punchesPage = {.title = "Punches"};

constexpr Part weaponsParts[] = {
    ammoRows,
    Submenu("Get a weapon", givePage).about("Every weapon of the game, by kind"),
    Submenu("Customize a gun", editorPage)
        .icon(icons::gunSwap)
        .about("Attachments, colours and finishes for the gun in your hand"),
    Submenu("My guns", inventoryPage).about("What you carry, and a loadout to come back to"),
    Submenu("Aimbot", aimbotPage).about("The gun aims by itself"),
    Submenu("Aim & sight", aimPage).about("No recoil, a laser, a triggerbot and other crosshairs"),
    Submenu("Bullets & damage", bulletsPage).about("What your shots do, and how hard they hit"),
    Submenu("Fun guns", funGunsPage).about("Shoot vehicles, people, objects or yourself"),
    Submenu("Punches", punchesPage).about("Harder, explosive or deadly"),
    Section("Without limits"),
    noLimitRows,
};

} // namespace

Page weaponsTree = {.title = "Weapons"};

namespace {

constexpr ArrangedPage pages[] = {
    {aimPage, aimParts},         {bulletsPage, bulletsParts}, {funGunsPage, funGunsParts},
    {punchesPage, punchesParts}, {weaponsTree, weaponsParts},
};

} // namespace

const ArrangedPages weaponsPages = pages;
