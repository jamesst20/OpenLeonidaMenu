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
    Submenu("Get a weapon", givePage),
    Submenu("Customize a gun", editorPage)
        .icon(icons::gunSwap)
        .about("Attachments, colours and finishes for the gun in your hand"),
    Submenu("My guns", inventoryPage),
    Submenu("Aimbot", aimbotPage),
    Submenu("Aim & sight", aimPage),
    Submenu("Bullets & damage", bulletsPage),
    Submenu("Fun guns", funGunsPage),
    Submenu("Punches", punchesPage),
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
