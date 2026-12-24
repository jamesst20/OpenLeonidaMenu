#pragma once

#include "ol/entity.hpp"
#include "ol/weapon.hpp"

/* The parts of guns, as a gun shop sells them: what is attached to them, and how they look. */

namespace ol {

/* Where a part goes. These are the same on all guns. Every model has slots of its own too, for what is attached to it:
 * WeaponPart::kind tells what those are for. */
enum class WeaponSlot : uint32_t {
    None = 0,

    Camo = 0x06ff21b4,
    CamoLayout = 0xe52c5697,
    Wood = 0x8cf182e6,
    Reticle = 0xee5c0db9,

    PrimaryMetalColour = 0x02474cd2,
    SecondaryMetalColour = 0x45302dec,
    TertiaryMetalColour = 0xaa5f82d3,
    InnerMetalColour = 0x197d1eb0,
    PrimaryPolymerColour = 0x8d89d952,
    SecondaryPolymerColour = 0x9d70dbeb,

    PrimaryMetalFinish = 0x6c9aa1b6,
    SecondaryMetalFinish = 0xcb1baf9f,
    TertiaryMetalFinish = 0x3dad1679,
    InnerMetalFinish = 0x79f7931e,
    PrimaryPolymerFinish = 0xcf468d2a,
    SecondaryPolymerFinish = 0xc312a58a,
};

enum class WeaponPartKind : uint8_t {
    Other,
    Optic,
    Sights,
    Muzzle,
    Barrel,
    Magazine,
    Magwell,
    Stock,
    Handguard,
    Grip,
    Foregrip,
    Light,
    Trigger,
    Look,      /* a camo, a colour or anything else that all guns can have */
    Signature, /* a look that only this model has */
};

struct WeaponPart {
    uint32_t id = 0; /* 0 for none */
    WeaponSlot slot = WeaponSlot::None;
    WeaponPartKind kind = WeaponPartKind::Other;
    bool isOptional = false; /* a gun works without it */

    explicit constexpr operator bool() const { return id != 0; }
    friend constexpr bool operator==(const WeaponPart &a, const WeaponPart &b) { return a.id == b.id; }
};

/* Enough room for all parts that fit a gun, and for those that are on it. */
inline constexpr int32_t mostGunParts = 2048;
inline constexpr int32_t mostPartsOnGun = 64;

/* In the player's language, or nullptr: many parts have no name. Do not keep it, like any gameText. */
const char *nameOf(const WeaponPart &part);

/* What sets parts of the same name apart, such as polished or matt, or nullptr. */
const char *finishOf(const WeaponPart &part);

/* A gun that somebody carries. Get one with person.inventory().gun(weapon). */
class Gun {
  public:
    explicit constexpr Gun(const Entity &owner, Weapon weapon) : owner_(owner), weapon_(weapon) {}

    [[nodiscard]] Weapon weapon() const { return weapon_; }

    /* Whether they have it and its parts can be changed. */
    explicit operator bool() const;

    /* What is in a slot, or an empty one. */
    [[nodiscard]] WeaponPart partIn(WeaponSlot slot) const;

    /* All that is on it. This and the next one write to `room`, and return what was used of it. */
    List<WeaponPart> parts(List<WeaponPart> room) const;

    /* Everything that can go on it. This goes through all items of the game, so do it when a page opens and not in
     * every frame. */
    List<WeaponPart> fittingParts(List<WeaponPart> room) const;

    /* These replace what is in the same slots. The change arrives some frames later. They return false when the game
     * refuses it. */
    bool fit(const WeaponPart &part) const { return fit(List<const WeaponPart>(&part, 1)); }
    bool fit(List<const WeaponPart> parts) const;

    bool takeOff(WeaponSlot slot) const { return takeOff(List<const WeaponSlot>(&slot, 1)); }
    bool takeOff(List<const WeaponSlot> slots) const;

    /* The game adds new parts unused, some frames after `fit`. Uses all of them, and returns whether there were any. */
    bool useParts() const;

    static constexpr auto partNeeds =
        listOf<natives::inventoryChangeBegin, natives::inventoryChangeAdd, natives::inventoryChangeCommit,
               natives::inventoryUseItem, addresses::inventoryOf, addresses::itemCatalog, addresses::noRequest,
               addresses::entityObject>;

  private:
    Entity owner_;
    Weapon weapon_;
};

} // namespace ol
