#pragma once

#include "ol/menu.hpp"
#include "ol/weapon.hpp"

/* What a menu shows about each weapon and tool. */

namespace ol {

enum class WeaponKind : uint8_t {
    Pistol,
    Revolver,
    SubmachineGun,
    Shotgun,
    AssaultRifle,
    TacticalRifle,
    SniperRifle,
    MachineGun,
    Launcher,
    Thrown,
    Melee,
    Sports,
    Tool,
};

inline constexpr int32_t weaponKinds = static_cast<int32_t>(WeaponKind::Tool) + 1;

struct WeaponInfo {
    const char *englishName = "";
    Texture picture;
    Weapon weapon = Weapon::None;
    uint32_t textKey = 0; /* of the name in the game, or 0 when it has none or gives several the same */
    WeaponKind kind = WeaponKind::Pistol;
};

/* Sorted by kind, then by name. */
List<const WeaponInfo> allWeapons();
List<const WeaponInfo> weaponsOf(WeaponKind kind);

/* Or nullptr. */
const WeaponInfo *infoOf(Weapon weapon);

/* In the player's language when the game has it, or else in English. Do not keep it, like any gameText. */
const char *nameOf(const WeaponInfo &info);

/* A title for a group, such as "Shotguns". */
const char *nameOf(WeaponKind kind);

} // namespace ol
