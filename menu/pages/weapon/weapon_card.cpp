#include "weapon/weapon_card.hpp"

#include "weapon/gun_power.hpp"

using namespace ol;

namespace {

constexpr const char *kindNames[] = {
    "Pistol",      "Revolver", "Submachine gun", "Shotgun",      "Assault rifle", "Tactical rifle", "Sniper rifle",
    "Machine gun", "Launcher", "Thrown weapon",  "Melee weapon", "Sports",        "Tool",
};
static_assert(count(kindNames) == weaponKinds, "one name for each kind");

/* The others have no magazine, though the game counts what is in a gas can the same way. */
constexpr bool hasMagazine(WeaponKind kind) {
    return kind <= WeaponKind::Launcher;
}

/* `part` is from 0 to 1. */
void addNumber(PictureFacts &out, const char *name, float number, float part) {
    char text[sizeof(PictureFacts::Bar::value)];
    TextWriter(text).append(static_cast<int32_t>(number + 0.5F));
    out.addBar(name, text, part);
}

void addPoints(PictureFacts &out, const char *name, float part) {
    addNumber(out, name, part * 100.0F, part);
}

/* A shotgun does ten times the damage of a pistol, so the bars grow with the root of it. */
void addDamage(PictureFacts &out, float damage) {
    constexpr float most = 165.0F;
    addNumber(out, "Damage", damage, clamp(__builtin_sqrtf(damage / most), 0.0F, 1.0F));
}

void addWeight(PictureFacts &out, float weight) {
    constexpr float heaviest = 12.0F;
    addNumber(out, "Weight", weight, clamp(weight / heaviest, 0.0F, 1.0F));
}

} // namespace

WeaponCard WeaponCard::of(Weapon weapon) {
    return {.weapon = weapon, .rounds = roundsOf(weapon)};
}

Texture WeaponCard::picture() const {
    const WeaponInfo *const info = infoOf(weapon);
    return info ? info->picture : Texture{};
}

void WeaponCard::write(PictureFacts &out) const {
    const WeaponInfo *const info = infoOf(weapon);
    if (!info) {
        return;
    }
    ShownWriter caption(out.caption);
    caption.append(MenuText{kindNames[static_cast<int32_t>(info->kind)]});
    if (rounds > 0 && hasMagazine(info->kind)) {
        caption.append(", ").write(rounds == 1 ? "{1} round" : "{1} rounds", rounds);
    }
    const GunPower power = GunPower::of(weapon);
    if (!power) {
        return;
    }
    addDamage(out, power.damage);
    addPoints(out, "Range", power.range);
    if (power.stability > 0.0F) {
        addPoints(out, "Stability", power.stability);
    }
    if (power.weight > 0.0F) {
        addWeight(out, power.weight);
    }
}
