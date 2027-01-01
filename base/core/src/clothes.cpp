#include "ol/clothes.hpp"
#include "core/outfit_abi.hpp"

#include "core/item_catalog.hpp"
#include "core/item_picture.hpp"
#include "core/item_text.hpp"
#include "core/outfit_keeper.hpp"
#include "core/owned_items.hpp"
#include "core/person_look.hpp"
#include "core/piece_table.hpp"
#include "core/spawn.hpp"
#include "ol/game.hpp"
#include "ol/game_text.hpp"
#include "ol/inventory.hpp"
#include "ol/outfit.hpp"
#include "ol/person.hpp"

namespace ol {

namespace {

constexpr uint32_t waitFrames = 300;
constexpr uint32_t usualStyle = 0x44e21c90;
constexpr uint32_t forMen = 0xba83522e; /* tags of items */
constexpr uint32_t forWomen = 0x207ec4af;

bool isGarmentSlot(ClothesSlot slot) {
    switch (slot) {
    case ClothesSlot::TShirts:
    case ClothesSlot::TankTops:
    case ClothesSlot::CropTops:
    case ClothesSlot::Corsets:
    case ClothesSlot::BaseTops:
    case ClothesSlot::Shirts:
    case ClothesSlot::Sweatshirts:
    case ClothesSlot::Hoodies:
    case ClothesSlot::Jackets:
    case ClothesSlot::Gilets:
    case ClothesSlot::BodyArmour:
    case ClothesSlot::ArmourArms:
    case ClothesSlot::Vests:
    case ClothesSlot::Coats:
    case ClothesSlot::Trousers:
    case ClothesSlot::Shorts:
    case ClothesSlot::Skirts:
    case ClothesSlot::BaseBottoms:
    case ClothesSlot::ArmourLegs:
    case ClothesSlot::Undies:
    case ClothesSlot::Underwear:
    case ClothesSlot::Dresses:
    case ClothesSlot::Overalls:
    case ClothesSlot::Swimsuits:
    case ClothesSlot::Costumes:
    case ClothesSlot::Bodysuit:
    case ClothesSlot::Lingerie:
    case ClothesSlot::Towel:
    case ClothesSlot::Shoes:
    case ClothesSlot::Boots:
    case ClothesSlot::Socks:
    case ClothesSlot::Hats:
    case ClothesSlot::Helmets:
    case ClothesSlot::Masks:
    case ClothesSlot::FaceCloths:
    case ClothesSlot::Headbands:
    case ClothesSlot::Headphones:
    case ClothesSlot::Goggles:
    case ClothesSlot::Sunglasses:
    case ClothesSlot::Glasses:
    case ClothesSlot::Gloves:
    case ClothesSlot::Watches:
    case ClothesSlot::Bracelets:
    case ClothesSlot::LeftBracelets:
    case ClothesSlot::Rings:
    case ClothesSlot::Necklaces:
    case ClothesSlot::Earrings:
    case ClothesSlot::LobePiercings:
    case ClothesSlot::LeftEarPiercings:
    case ClothesSlot::RightEarPiercings:
    case ClothesSlot::NosePiercings:
    case ClothesSlot::LipPiercings:
    case ClothesSlot::LeftBrowPiercings:
    case ClothesSlot::RightBrowPiercings:
    case ClothesSlot::Grillz:
    case ClothesSlot::Anklets:
    case ClothesSlot::Aprons:
    case ClothesSlot::BackPacks:
    case ClothesSlot::Badges:
    case ClothesSlot::BagStraps:
    case ClothesSlot::Camera:
    case ClothesSlot::Cape:
    case ClothesSlot::GunStraps:
    case ClothesSlot::HolstersLeg:
    case ClothesSlot::Lights:
    case ClothesSlot::Medical:
    case ClothesSlot::Slings:
    case ClothesSlot::Suspenders:
    case ClothesSlot::Tapes:
    case ClothesSlot::Wigs:
    case ClothesSlot::Neckwear:
    case ClothesSlot::HairAccessories:
        return true;
    default:
        return false;
    }
}

/* NPC-only pieces are not always in the item catalog, so fall back to their slot.
 * Unknown slots are body parts or tattoos, which must stay on. */
bool isGarmentPiece(const ClothesPiece &piece, const ItemCatalog &catalog) {
    if (isGarmentSlot(piece.slot)) {
        return true;
    }
    return catalog.find(piece.id).group == ItemGroup::Garment;
}

/* --- All pieces of the game ------------------------------------------------------------------------ */

using detail::eachPattern;
using detail::eachProperty;
using detail::eachWay;
using detail::firstValueOf;
using detail::infoOf;
using detail::PieceInfo;
using detail::PieceProperty;
using detail::PieceWay;
using detail::visitAllPieces;

constexpr uint32_t family = 0xa9473ab4; /* properties: of pieces that are worn in the same ways */
constexpr uint32_t motocrossBoots = 0xb0bac176;
constexpr uint32_t kneeHighBoots = 0xfd50d676;
constexpr uint32_t allStyles = 0x1c65c1aa; /* the ways to wear a piece */
constexpr uint32_t mainColour = 0xe60617ae;
constexpr uint32_t allTags = 0x2f77d9;
constexpr uint32_t isOpenTag = 0x74077ca0; /* of a way: the game wants something under it */
constexpr uint32_t ownKind = 0xd4a5bd74;   /* of a way that goes with other things than the rest of its slot */
constexpr uint32_t styleOfShortShirts = 0xd0e9dcbf;
constexpr uint32_t styleOfLongShirts = 0x88b2d58c;
constexpr uint32_t stylesWithHoodUp[] = {textKeyOf("hoodup"), textKeyOf("open_hoodup")};

ClothesSlot slotOf(uint32_t piece) {
    return infoOf(piece).slot;
}

bool isWearable(const CatalogItem &item) {
    return item.group == ItemGroup::Garment || item.group == ItemGroup::Body;
}

MadeFor madeForOf(const CatalogItem &item) {
    MadeFor madeFor = MadeFor::Anyone;
    visitTags(item, [&](uint32_t tag) {
        if (tag == forMen) {
            madeFor = MadeFor::Men;
        } else if (tag == forWomen) {
            madeFor = MadeFor::Women;
        }
    });
    return madeFor;
}

/* --- Tattoos ---------------------------------------------------------------------------------------- */

constexpr uint32_t tattoo = 0x81da4472; /* a kind of item */

struct TattooSlot {
    uint32_t slot;
    TattooArea area;
};

constexpr TattooSlot tattooSlots[] = {
    {.slot = textKeyOf("tattoofacebrowlt"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattoofaceearltbck"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattoofaceearltlwr"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattoofaceearrtfrt"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattoofaceearrtlwr"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattoofacetemplert"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattooneckbck"), .area = TattooArea::Neck},
    {.slot = textKeyOf("tattooneckctr"), .area = TattooArea::Neck},
    {.slot = textKeyOf("tattoonecklt"), .area = TattooArea::Neck},
    {.slot = textKeyOf("tattooneckrt"), .area = TattooArea::Neck},
    {.slot = textKeyOf("tattoochestctr"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattoochestfull"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattoochestlt"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattoochestrt"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattootorsoctr"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattootorsofrt"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattootorsort"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattoostomach"), .area = TattooArea::Stomach},
    {.slot = textKeyOf("tattoostomachctr"), .area = TattooArea::Stomach},
    {.slot = textKeyOf("tattoobackctr"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackfull"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobacklwr"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobacklwrctr"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackmid"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackupr"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackuprctr"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackuprlt"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackuprrt"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattooarmelbowltbck"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmlwrltbck"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmlwrltinn"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmlwrltout"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmshoulderlt"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmsleevelt"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmuprltbck"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmuprltfrt"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmuprltout"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmelbowrtbck"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmlwrrt"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmlwrrtbck"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmlwrrtinn"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmlwrrtout"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmshoulderrt"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmsleevert"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmuprrtbck"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmuprrtinn"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmuprrtout"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattoohandfingerslt"), .area = TattooArea::Hands},
    {.slot = textKeyOf("tattoohandfingersrt"), .area = TattooArea::Hands},
    {.slot = textKeyOf("tattoohandlt"), .area = TattooArea::Hands},
    {.slot = textKeyOf("tattoohandrt"), .area = TattooArea::Hands},
    {.slot = textKeyOf("tattoohandthumbrt"), .area = TattooArea::Hands},
    {.slot = textKeyOf("tattoolegkneelt"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleglwrlt"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleglwrltbck"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleglwrltfrt"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleglwrltout"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattoolegsleevelt"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleguprltbck"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleguprltfrt"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleguprltout"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattoolegkneert"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattoolegkneertbck"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattoolegkneertlt"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleglwrrt"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleglwrrtbck"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleglwrrtinn"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleglwrrtout"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattoolegsleevert"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattoolegsleevertlt"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleguprrtbck"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleguprrtfrt"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleguprrtlt"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleguprrtltbck"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleguprrtout"), .area = TattooArea::RightLeg},
};

TattooArea tattooAreaOf(const CatalogItem &item, ClothesSlot slot) {
    if (item.group != ItemGroup::Body || memory::read<uint32_t>(item.type) != tattoo) {
        return TattooArea::None;
    }
    for (const TattooSlot &known : tattooSlots) {
        if (known.slot == static_cast<uint32_t>(slot)) {
            return known.area;
        }
    }
    return TattooArea::Other;
}

/* --- What a person wears --------------------------------------------------------------------------- */

using detail::Look;

struct WornPiece {
    uintptr_t info;
    uintptr_t choice;
    uint8_t unknown[0x18];
};

static_assert(sizeof(WornPiece) == 0x28, "what people wear must match the game");

struct StyledPiece {
    uint32_t id;
    uint32_t style;
};

/* Calls `visit` for each piece until it returns true. */
template <typename Visit> void visitWorn(const Entity &wearer, Visit visit) {
    constexpr uint32_t inGroup = 3;
    const uintptr_t look = detail::lookOf(wearer);
    const uint32_t count = look ? memory::read<uint32_t>(look + offsetof(Look, count)) : 0;
    for (uint32_t i = 0; i < count && i < mostClothesOnPerson; i++) {
        const uintptr_t group =
            memory::readPointer(look + offsetof(Look, groups) + ((i / inGroup) * sizeof(uintptr_t)));
        const auto worn = memory::read<WornPiece>(group + ((i % inGroup) * sizeof(WornPiece)));
        if (group != 0 && worn.choice != 0 && visit(memory::read<StyledPiece>(worn.choice))) {
            return;
        }
    }
}

ClothesPiece wornPieceOf(const StyledPiece &worn, ClothesSlot slot) {
    return {.id = worn.id, .slot = slot, .style = worn.style, .madeFor = madeForOf(ItemCatalog().find(worn.id))};
}

/* --- Ways to wear a piece ------------------------------------------------------------------------- */

template <typename Owner> bool isTagged(const Owner &owner, uint32_t tag) {
    constexpr uint32_t mostTags = 32;
    bool isFound = false;
    eachProperty(owner, [&](const PieceProperty &property) {
        for (uint32_t i = 0; property.key == allTags && property.values != 0 && i < property.valueCount && i < mostTags;
             i++) {
            isFound = isFound || memory::read<uint32_t>(property.values + (i * sizeof(uint32_t))) == tag;
        }
    });
    return isFound;
}

/* Whether the game says something about one way to wear a piece, and not about the piece itself. */
bool isWayTagged(uint32_t piece, uint32_t style, uint32_t tag) {
    bool isFound = false;
    eachPattern(piece, [&](const PieceInfo &info) {
        eachWay(info, [&](const PieceWay &way) { isFound = isFound || (way.style == style && isTagged(way, tag)); });
    });
    return isFound;
}

/* --- What goes together ---------------------------------------------------------------------------- */

/* The game's table of what nobody can wear together, sorted by kind. */
struct ClashTable {
    uintptr_t clashes;
    uint16_t count;
};

/* A kind is a slot, or what some ways to wear a piece have instead. */
struct Clash {
    uint32_t kind;
    uint8_t unknown1[0x10];
    uint32_t otherCount;
    uintptr_t others; /* the kinds that do not go with it */
    uint8_t unknown2[0x8];
};

static_assert(offsetof(Clash, others) == 0x18, "the table of clashes must match the game");
static_assert(sizeof(Clash) == 0x28, "the table of clashes must match the game");

uint32_t kindOf(uint32_t piece, uint32_t style) {
    uint32_t kind = 0;
    eachPattern(piece, [&](const PieceInfo &info) {
        eachWay(info, [&](const PieceWay &way) {
            if (kind == 0 && way.style == style) {
                eachProperty(way, [&](const PieceProperty &property) {
                    kind = property.key == ownKind ? firstValueOf(property) : kind;
                });
            }
        });
    });
    return kind != 0 ? kind : static_cast<uint32_t>(slotOf(piece));
}

Clash clashesOf(uint32_t kind) {
    const auto table = memory::read<ClashTable>(addresses::outfitClashes.get());
    uint32_t first = 0;
    uint32_t end = table.count;
    while (first < end) {
        const uint32_t middle = first + ((end - first) / 2);
        const auto found = memory::read<Clash>(table.clashes + (middle * sizeof(Clash)));
        if (found.kind == kind) {
            return found;
        }
        if (found.kind < kind) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return {};
}

/* The table has each pair in both directions. */
bool isClash(uint32_t kind, uint32_t other) {
    constexpr uint32_t mostOthers = 256;
    uint32_t others[mostOthers];
    const Clash clash = clashesOf(kind);
    const uint32_t count = clash.otherCount < mostOthers ? clash.otherCount : mostOthers;
    memory::readBytes(clash.others, others, count * sizeof(uint32_t));
    for (uint32_t i = 0; i < count; i++) {
        if (others[i] == other) {
            return true;
        }
    }
    return false;
}

/* Whether the game takes one of these off for a piece in this style, or the other way round. */
bool isClashing(uint32_t piece, uint32_t style, List<const ClothesPiece> others) {
    const uint32_t kind = others.size() > 0 ? kindOf(piece, style) : 0;
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesPiece &other : others) {
        if (other.id != piece && isClash(kind, kindOf(other.id, other.style))) {
            return true;
        }
    }
    return false;
}

/* Lower is better. The game shows holes or stretched parts when a piece is worn in a way that it does not have. */
int32_t rankOf(uint32_t style) {
    if (style == usualStyle) {
        return 0;
    }
    if (style == styleOfShortShirts || style == styleOfLongShirts) {
        return 1;
    }
    for (const uint32_t withHoodUp : stylesWithHoodUp) { /* a hat goes through it */
        if (style == withHoodUp) {
            return 3;
        }
    }
    return 2;
}

/* Whether a garment is worn over what is under it, or must cover the body by itself. */
enum class Layer : uint8_t { Over, Alone };

/* How to wear a piece that nobody picked a way for. Many have no usual one: most sneakers, hoodies and shirts. The
 * game lists the ways with the piece, or with its pattern. One that goes with the others is better, but not when it
 * leaves the body bare. */
uint32_t plainStyleOf(uint32_t piece, Layer layer, List<const ClothesPiece> others = {}) {
    constexpr uint32_t mostStyles = 32;
    constexpr int32_t clashing = 4; /* worse than all that are not */
    constexpr int32_t open = 2 * clashing;
    constexpr int32_t worst = 2 * open;
    uint32_t best = usualStyle;
    int32_t rank = worst;
    const auto look = [&](const PieceProperty &property) {
        for (uint32_t i = 0;
             property.key == allStyles && property.values != 0 && i < property.valueCount && i < mostStyles; i++) {
            const auto style = memory::read<uint32_t>(property.values + (i * sizeof(uint32_t)));
            const bool isOpen = layer == Layer::Alone && isWayTagged(piece, style, isOpenTag);
            const int32_t rankHere =
                rankOf(style) + (isOpen ? open : 0) + (isClashing(piece, style, others) ? clashing : 0);
            if (rankHere < rank) {
                rank = rankHere;
                best = style;
            }
        }
    };
    const PieceInfo info = infoOf(piece);
    eachProperty(info, look);
    if (rank == worst && info.pattern != 0) {
        eachProperty(infoOf(info.pattern), look);
    }
    return best;
}

/* --- Changes ---------------------------------------------------------------------------------------- */

/* An outfit that scripts fill piece by piece. The game has room for some of these. */
struct Draft {
    uint64_t id;
    uint32_t variant;
    uint8_t unknown1[0x40];
    uint32_t count;
    uintptr_t pieces;
    uint8_t unknown2[0x28];
};

static_assert(offsetof(Draft, count) == 0x4c, "outfit drafts must match the game");
static_assert(sizeof(Draft) == 0x80, "outfit drafts must match the game");

using UnusedOptions = detail::OutfitLoadOptions;

constexpr ClothesSlot tops[] = {
    ClothesSlot::TShirts, ClothesSlot::TankTops,    ClothesSlot::CropTops, ClothesSlot::Corsets,
    ClothesSlot::Shirts,  ClothesSlot::Sweatshirts, ClothesSlot::Hoodies,
};
constexpr ClothesSlot bottoms[] = {
    ClothesSlot::Trousers,
    ClothesSlot::Shorts,
    ClothesSlot::Skirts,
    ClothesSlot::BaseBottoms,
};
constexpr ClothesSlot notUnderJackets[] = {
    ClothesSlot::Shirts,
    ClothesSlot::Sweatshirts,
    ClothesSlot::Hoodies,
};
constexpr ClothesSlot inOnePiece[] = {
    ClothesSlot::Dresses,
    ClothesSlot::Overalls,
    ClothesSlot::Swimsuits,
    ClothesSlot::Costumes,
};

constexpr ClothesSlot footwear[] = {
    ClothesSlot::Shoes,
    ClothesSlot::Boots,
};
constexpr ClothesSlot overTops[] = {
    ClothesSlot::Jackets, ClothesSlot::Gilets,     ClothesSlot::Vests,
    ClothesSlot::Coats,   ClothesSlot::BodyArmour, ClothesSlot::ArmourArms,
};
constexpr ClothesSlot underwear[] = {
    ClothesSlot::Undies, ClothesSlot::Underwear, ClothesSlot::Lingerie, ClothesSlot::Bodysuit, ClothesSlot::Towel,
};

/* What covers the body under something open. */
constexpr ClothesSlot underTops[] = {
    ClothesSlot::TShirts,   ClothesSlot::TankTops, ClothesSlot::CropTops, ClothesSlot::Corsets,  ClothesSlot::Dresses,
    ClothesSlot::Swimsuits, ClothesSlot::Costumes, ClothesSlot::Bodysuit, ClothesSlot::Lingerie,
};

bool contains(List<const ClothesSlot> slots, ClothesSlot wanted) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesSlot slot : slots) {
        if (slot == wanted) {
            return true;
        }
    }
    return false;
}

/* Whether somebody would be bare without what is in a slot. */
bool isCovering(ClothesSlot slot) {
    return contains(tops, slot) || contains(bottoms, slot) || contains(inOnePiece, slot) ||
           slot == ClothesSlot::BaseTops;
}

/* What makes room for a new piece that does not go with it. */
bool isOuterwear(ClothesSlot slot) {
    return isCovering(slot) || contains(overTops, slot) || contains(footwear, slot) || slot == ClothesSlot::ArmourLegs;
}

/* Whether a new piece takes the place of one that is worn. The game replaces most of what does not go together, but
 * only when it puts the outfit on. */
bool replaces(ClothesSlot added, ClothesSlot worn) {
    if (added == worn) {
        return true;
    }
    if (added == ClothesSlot::Jackets) {
        return contains(notUnderJackets, worn);
    }
    if (contains(notUnderJackets, added) && worn == ClothesSlot::Jackets) {
        return true;
    }
    if (contains(tops, added) || contains(bottoms, added)) {
        return contains(inOnePiece, worn);
    }
    return contains(inOnePiece, added) &&
           (contains(inOnePiece, worn) || contains(tops, worn) || contains(bottoms, worn));
}

bool isReplacedBy(List<const ClothesPiece> added, ClothesSlot worn) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesPiece &piece : added) {
        if (replaces(piece.slot, worn)) {
            return true;
        }
    }
    return false;
}

/* Whether a piece in a slot has something under it that stays on with it. */
template <typename IsWorn> Layer layerOf(ClothesSlot slot, const IsWorn &isWorn) {
    for (const ClothesSlot under : underTops) {
        if (!replaces(slot, under) && isWorn(under)) {
            return Layer::Over;
        }
    }
    return Layer::Alone;
}

template <typename IsWorn> bool isAnyWorn(List<const ClothesSlot> slots, const IsWorn &isWorn) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesSlot slot : slots) {
        if (isWorn(slot)) {
            return true;
        }
    }
    return false;
}

template <typename IsWorn> bool isTopWorn(const IsWorn &isWorn) {
    return isAnyWorn(tops, isWorn) || isAnyWorn(inOnePiece, isWorn) || isWorn(ClothesSlot::BaseTops);
}

struct Missing {
    bool top = false;
    bool bottom = false;

    explicit constexpr operator bool() const { return top || bottom; }
};

/* What somebody still needs before they go out. */
template <typename IsWorn> Missing missingFrom(MadeFor madeFor, const IsWorn &isWorn) {
    if (isAnyWorn(inOnePiece, isWorn)) {
        return {};
    }
    const bool needsTop = madeFor != MadeFor::Men || isWorn(ClothesSlot::Jackets);
    return {.top = needsTop && !isTopWorn(isWorn), .bottom = !isAnyWorn(bottoms, isWorn)};
}

/* Changes the clothes of one person at a time. */
class Tailor {
  public:
    bool start(const Entity &wearer, List<const ClothesPiece> putOn, List<const ClothesSlot> takeOff,
               bool dressed = true) {
        step_ = Step::Change;
        return isReadyFor(wearer) && draftAnew([&] { return fill(putOn, takeOff, dressed); });
    }

    /* The game makes an outfit once, and uses it again for the same pieces until nobody wears it any more. So when it
     * would be the same one, they go without a small piece for a moment. */
    bool renew(const Entity &wearer) {
        isRenewed_ = false;
        step_ = Step::Same;
        return isReadyFor(wearer) && draftAnew([] { return true; });
    }

    [[nodiscard]] bool isBusy() const { return isBusy_; }
    [[nodiscard]] bool isRenewed() const { return isRenewed_; }

    void update() {
        if (!isBusy_) {
            return;
        }
        if (wearer_ && step_ == Step::Dressing) {
            waitUntilWorn();
            return;
        }
        const bool isLoaded = outfit_.isLoaded();
        if (!wearer_ || (!isLoaded && pacedFrames() - started_ > waitFrames)) {
            free();
        } else if (step_ == Step::Unloading) {
            putBackOn();
        } else if (isLoaded) {
            takeStep();
        }
    }

    void reset() {
        isBusy_ = false;
        hasDraft_ = false;
    }

    void stop() { free(); }

  private:
    static constexpr uint32_t noDraft = 0xffff;

    /* All but the first and the last are for renew(). */
    enum class Step : uint8_t { Change, Same, WithoutOne, Unloading, Whole, Dressing };

    bool isReadyFor(const Entity &wearer) {
        if (isBusy_ || !wearer || !areKnown(needs<Clothes::needs>)) {
            return false;
        }
        wearer_ = Person(wearer.handle());
        return true;
    }

    /* Loads what they wear with a change to it. */
    template <typename Change> bool draftAnew(const Change &change) {
        draft_ = natives::outfitDraftCreate.call<uint32_t>(0, 0);
        hasDraft_ = (draft_ & noDraft) != noDraft;
        started_ = pacedFrames();
        isBusy_ = hasDraft_ && natives::outfitDraftCopy.call<bool>(wearer_, draft_) && change() && load();
        if (!isBusy_) {
            free();
        }
        return isBusy_;
    }

    void takeStep() {
        if (step_ == Step::Same && outfit_ == wearer_.outfit()) {
            takeOneOff();
            return;
        }
        if (step_ == Step::Change || step_ == Step::Same || needsFirstOutfit()) {
            wearer_.wearEdited(outfit_);
        } else {
            wearer_.wear(outfit_);
        }
        if (step_ == Step::WithoutOne) {
            freeDraft();
            step_ = Step::Unloading;
            started_ = pacedFrames();
            return;
        }
        isRenewed_ = isRenewed_ || step_ == Step::Same;
        freeDraft();
        step_ = Step::Dressing;
        started_ = pacedFrames();
        waitUntilWorn();
    }

    /* The game dresses them some frames after it was told to. Until then, a copy of their clothes has the old ones. */
    void waitUntilWorn() {
        constexpr uint32_t dressFrames = 60;
        if (wearer_.outfit() == outfit_ || pacedFrames() - started_ > dressFrames) {
            free();
        }
    }

    /* Whether pieces of theirs are only there while another outfit is loaded. */
    [[nodiscard]] bool needsFirstOutfit() const {
        const Outfit first = keptOutfitOf(wearer_);
        return first && first != whole_;
    }

    void takeOneOff() {
        constexpr ClothesSlot smallest[] = {ClothesSlot::Lashes, ClothesSlot::Brows, ClothesSlot::HairColour};
        whole_ = outfit_;
        left_ = {};
        for (const ClothesSlot slot : smallest) {
            left_ = left_ ? left_ : wearer_.clothes().pieceIn(slot);
        }
        free();
        step_ = Step::WithoutOne;
        if (left_) {
            draftAnew([this] {
                natives::outfitDraftRemove.call(draft_, left_.id);
                return true;
            });
        }
    }

    void putBackOn() {
        constexpr uint32_t unloadFrames = 120;
        const Outfit worn = wearer_.outfit();
        const bool isUnloaded = !whole_.isLoaded();
        if ((worn != outfit_ || !isUnloaded) && pacedFrames() - started_ < unloadFrames) {
            return;
        }
        if (worn != outfit_) { /* the game dressed them in the meantime */
            free();
            return;
        }
        isRenewed_ = isUnloaded;
        step_ = Step::Whole;
        draftAnew([this] { return addStyled(left_); });
    }

    [[nodiscard]] uintptr_t address() const {
        return addresses::outfitDrafts.get() + ((draft_ & noDraft) * sizeof(Draft));
    }

    /* Calls `visit` for each piece of the draft until it returns true. */
    template <typename Visit> void visitDrafted(const Visit &visit) const {
        const auto draft = memory::read<Draft>(address());
        for (uint32_t i = 0; i < draft.count; i++) {
            const auto piece = memory::read<StyledPiece>(draft.pieces + (i * sizeof(StyledPiece)));
            if (visit(ClothesPiece{.id = piece.id, .slot = slotOf(piece.id), .style = piece.style})) {
                return;
            }
        }
    }

    /* The pieces of the draft in some slots, in `room`. */
    template <typename Test> List<ClothesPiece> drafted(List<ClothesPiece> room, const Test &isWanted) const {
        int32_t used = 0;
        visitDrafted([&](const ClothesPiece &piece) {
            if (used < room.size() && isWanted(piece.slot)) {
                room[used++] = piece;
            }
            return used == room.size();
        });
        return {room.begin(), used};
    }

    [[nodiscard]] uint32_t pieceIn(ClothesSlot slot) const {
        uint32_t found = 0;
        visitDrafted([&](const ClothesPiece &piece) {
            found = piece.slot == slot ? piece.id : 0;
            return found != 0;
        });
        return found;
    }

    [[nodiscard]] bool has(ClothesSlot slot) const { return pieceIn(slot) != 0; }

    void removeFrom(ClothesSlot slot) const {
        if (const uint32_t piece = pieceIn(slot)) {
            natives::outfitDraftRemove.call(draft_, piece);
        }
    }

    /* Takes out what the new pieces take the place of. Returns it, in room that the next call uses again. */
    [[nodiscard]] List<const ClothesPiece> makeRoomFor(List<const ClothesPiece> putOn) const {
        static ClothesPiece room[mostClothesOnPerson];
        const List<const ClothesPiece> removed =
            drafted(room, [&](ClothesSlot slot) { return slot != ClothesSlot::None && isReplacedBy(putOn, slot); });
        for (const ClothesPiece &piece : removed) {
            natives::outfitDraftRemove.call(draft_, piece.id);
        }
        return removed;
    }

    /* Returns false when the game refuses all of them. What had to make room for a refused one stays on. */
    [[nodiscard]] bool addInPlace(List<const ClothesPiece> putOn, bool dressed) const {
        static ClothesPiece accepted[mostClothesOnPerson];
        const List<const ClothesPiece> removed = makeRoomFor(putOn);
        int32_t used = 0;
        for (const ClothesPiece &piece : putOn) {
            if (used < count(accepted) && (dressed ? addTogether(piece, putOn) : add(piece, putOn))) {
                accepted[used++] = piece;
            }
        }
        for (const ClothesPiece &old : removed) {
            if (isReplacedBy({accepted, used}, old.slot)) {
                continue;
            }
            if (dressed && isOuterwear(old.slot)) {
                addIfItGoes(old);
            } else {
                add(old);
            }
        }
        return used > 0;
    }

    /* `others` are put on in the same change, and `rivals` are worn. */
    [[nodiscard]] uint32_t styleFor(const ClothesPiece &piece, List<const ClothesPiece> others,
                                    List<const ClothesPiece> rivals = {}) const {
        const Layer layer = layerOf(piece.slot, [&](ClothesSlot slot) {
            bool isWorn = has(slot);
            for (const ClothesPiece &other : others) {
                isWorn = isWorn || other.slot == slot;
            }
            return isWorn;
        });
        return piece.style != 0 ? piece.style : plainStyleOf(piece.id, layer, rivals);
    }

    [[nodiscard]] bool addStyled(const ClothesPiece &piece) const {
        return natives::outfitDraftAdd.call<bool>(draft_, piece.id | (uint64_t{piece.style} << 32U));
    }

    bool add(ClothesPiece piece, List<const ClothesPiece> others = {}) const {
        piece.style = styleFor(piece, others);
        return addStyled(piece);
    }

    /* The game takes off what does not go together, without a word. So the new piece stays, and the others that do not
     * go with it are worn in another way or make room. An accessory is refused instead: nobody undresses for a
     * necklace. */
    [[nodiscard]] bool addTogether(ClothesPiece piece, List<const ClothesPiece> others) const {
        static ClothesPiece room[mostClothesOnPerson];
        if (!isGarmentSlot(piece.slot) || contains(underwear, piece.slot)) {
            return add(piece, others);
        }
        const bool isAccessory = !isOuterwear(piece.slot);
        const List<const ClothesPiece> rivals = drafted(room, isAccessory ? isCovering : isOuterwear);
        piece.style = styleFor(piece, others, rivals);
        if ((isAccessory && isClashing(piece.id, piece.style, rivals)) || !addStyled(piece)) {
            return false;
        }
        for (const ClothesPiece &rival : rivals) {
            if (rival.id != piece.id && isClashing(rival.id, rival.style, {&piece, 1})) {
                natives::outfitDraftRemove.call(draft_, rival.id);
                addIfItGoes({.id = rival.id, .slot = rival.slot});
            }
        }
        return true;
    }

    /* Adds a piece in a way that goes with all others, if it has one. */
    bool addIfItGoes(ClothesPiece piece) const {
        static ClothesPiece room[mostClothesOnPerson];
        const List<const ClothesPiece> rivals = drafted(room, isOuterwear);
        piece.style = styleFor(piece, {}, rivals);
        return !isClashing(piece.id, piece.style, rivals) && addStyled(piece);
    }

    /* Adds something simple from the shops that goes with the rest. */
    bool addAnyFrom(ClothesSlot slot, MadeFor madeFor) const {
        const ItemCatalog catalog;
        for (uint32_t i = 0; i < catalog.size(); i++) {
            const CatalogItem item = catalog.at(i);
            if (item.group == ItemGroup::Garment && madeForOf(item) == madeFor && slotOf(item.id) == slot &&
                addIfItGoes({.id = item.id, .slot = slot})) {
                return true;
            }
        }
        return false;
    }

    /* The same from the first slot that has something. */
    bool addAnyFrom(List<const ClothesSlot> slots, MadeFor madeFor) const {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const ClothesSlot slot : slots) {
            if (addAnyFrom(slot, madeFor)) {
                return true;
            }
        }
        return false;
    }

    /* What somebody had on before new pieces took its place. */
    struct Before {
        bool top;
        bool shoes;
    };

    [[nodiscard]] Before before() const {
        const auto isWorn = [this](ClothesSlot slot) { return has(slot); };
        return {.top = isTopWorn(isWorn) || has(ClothesSlot::Jackets), .shoes = isAnyWorn(footwear, isWorn)};
    }

    [[nodiscard]] bool addMissing(MadeFor madeFor, const Before &before) const {
        constexpr ClothesSlot simpleTops[] = {
            ClothesSlot::TShirts,
            ClothesSlot::TankTops,
            ClothesSlot::CropTops,
        };
        const auto isWorn = [this](ClothesSlot slot) { return has(slot); };
        const Missing missing = missingFrom(madeFor, isWorn);
        const bool isTopLost = before.top && !isTopWorn(isWorn);
        if (((missing.top || isTopLost) && !addAnyFrom(simpleTops, madeFor)) ||
            (missing.bottom && !addAnyFrom(ClothesSlot::Trousers, madeFor))) {
            return false;
        }
        if (before.shoes && !isAnyWorn(footwear, isWorn)) {
            addAnyFrom(footwear, madeFor);
        }
        return true;
    }

    [[nodiscard]] bool fill(List<const ClothesPiece> putOn, List<const ClothesSlot> takeOff, bool dressed) const {
        const Clothes clothes = wearer_.clothes();
        /* Who is dressed stays dressed. Everybody else can put an outfit together piece by piece. */
        const bool staysDressed = dressed && clothes.isDressed();
        for (const ClothesSlot slot : takeOff) {
            removeFrom(slot);
        }
        const Before worn = before();
        if (putOn.size() > 0 && !addInPlace(putOn, dressed)) {
            return false;
        }
        return !staysDressed || addMissing(clothes.madeFor(), worn);
    }

    [[nodiscard]] bool load() {
        constexpr int32_t options = 6;
        auto *const load = addresses::outfitDraftLoad.function<bool(uint32_t, int32_t, UnusedOptions)>();
        if (!load(draft_, options, {})) {
            return false;
        }
        const auto draft = memory::read<Draft>(address());
        outfit_ = {.id = draft.id, .variant = draft.variant};
        return true;
    }

    void freeDraft() {
        if (hasDraft_) {
            natives::outfitDraftFree.call(draft_);
        }
        hasDraft_ = false;
    }

    void free() {
        freeDraft();
        isBusy_ = false;
    }

    bool isBusy_ = false;
    bool hasDraft_ = false;
    bool isRenewed_ = false;
    Step step_ = Step::Change;
    uint32_t draft_ = 0;
    uint32_t started_ = 0;
    Person wearer_;
    Outfit outfit_;
    Outfit whole_;
    ClothesPiece left_; /* what they go without for a moment */
};

Tailor tailor;

/* The text of a colour, which many garments share. */
uint32_t colourKeyOf(const CatalogItem &item, const ClothesPiece &piece) {
    return itemTextKey(piece.id, item.group == ItemGroup::Garment ? ItemText::Name : ItemText::Finish);
}

/* Which colour most garments have, out of those that are counted. */
class ColourCount {
  public:
    void add(ClothesColour colour) {
        int32_t i = 0;
        while (i < used_ && counts_[i].colour != colour) {
            i++;
        }
        if (i == most) {
            return;
        }
        used_ = i == used_ ? used_ + 1 : used_;
        counts_[i].colour = colour;
        counts_[i].garments++;
    }

    [[nodiscard]] ClothesColour winner() const {
        Count best;
        for (const Count &count : counts_) {
            best = count.garments > best.garments ? count : best;
        }
        return best.colour;
    }

  private:
    struct Count {
        ClothesColour colour = ClothesColour::Unknown;
        int32_t garments = 0;
    };

    static constexpr int32_t most = 24; /* more than there are colours */
    Count counts_[most];
    int32_t used_ = 0;
};

/* --- The wardrobe of a character ------------------------------------------------------------------- */

constexpr uint32_t wardrobe = textKeyOf("wardrobe");
constexpr uint32_t armourInWardrobe = textKeyOf("slotid_wardrobe_armor_torso");
constexpr uint32_t stopsBullets = 0x1868c65d; /* a tag: motocross protectors go into the same slot without it */

/* Calls `visit` for the wardrobe of who the inventory is of, if there is one. */
template <typename Visit> void visitWardrobe(const InventoryData &all, Visit visit) {
    for (const uintptr_t holder : all.holders) {
        if (holder != 0) {
            const auto owned = memory::read<OwnedItem>(holder);
            if (owned.info != 0 && itemOf(owned) == wardrobe) {
                visit(owned);
                return;
            }
        }
    }
}

/* Calls `visit` for each body armour in it until it returns true. */
template <typename Visit> void visitOwnArmour(const InventoryData &all, Visit visit) {
    visitWardrobe(all, [&](const OwnedItem &holder) {
        visitChildren(holder, [&](const OwnedItem &item) { return item.slot == armourInWardrobe && visit(item); });
    });
}

bool isBodyArmour(uint32_t piece) {
    bool isFound = false;
    eachPattern(piece, [&](const PieceInfo &info) { isFound = isFound || isTagged(info, stopsBullets); });
    return isFound;
}

MadeFor madeForOf(const InventoryData &all) {
    switch (all.character) {
    case textKeyOf("slotid_character_0"):
        return MadeFor::Women;
    case textKeyOf("slotid_character_1"):
        return MadeFor::Men;
    default:
        return MadeFor::Anyone;
    }
}

} // namespace

const char *nameOf(const ClothesPiece &piece) {
    const bool isGarment = ItemCatalog().find(piece.id).group == ItemGroup::Garment;
    return gameText(itemTextKey(piece.id, isGarment ? ItemText::Finish : ItemText::Name));
}

bool goesWith(const ClothesPiece &shoes, ClothesSlot bottom) {
    uint32_t kind = 0;
    eachProperty(infoOf(shoes.id), [&](const PieceProperty &property) {
        if (property.key == family) {
            kind = firstValueOf(property);
        }
    });
    const bool fitsBottom = kind != kneeHighBoots || bottom == ClothesSlot::Shorts || bottom == ClothesSlot::Skirts;
    return kind != motocrossBoots && fitsBottom;
}

const char *colourOf(const ClothesPiece &piece) {
    return gameText(colourKeyOf(ItemCatalog().find(piece.id), piece));
}

ClothesColour mainColourOf(const ClothesPiece &piece) {
    auto colour = ClothesColour::Unknown;
    eachProperty(infoOf(piece.id), [&](const PieceProperty &property) {
        if (property.key == mainColour) {
            colour = ClothesColour{firstValueOf(property)};
        }
    });
    return colour;
}

ClothesColour likelyColourOf(const ClothesPiece &piece) {
    const ItemCatalog catalog;
    const ClothesColour own = mainColourOf(piece);
    const uint32_t text = own == ClothesColour::Unknown ? colourKeyOf(catalog.find(piece.id), piece) : 0;
    if (text == 0) {
        return own;
    }
    ColourCount colours;
    for (uint32_t i = 0; i < catalog.size(); i++) {
        const CatalogItem item = catalog.at(i);
        const ClothesPiece other = {.id = item.id};
        if (item.group != ItemGroup::Garment || colourKeyOf(item, other) != text) {
            continue;
        }
        if (const ClothesColour colour = mainColourOf(other); colour != ClothesColour::Unknown) {
            colours.add(colour);
        }
    }
    return colours.winner();
}

bool hides(const ClothesPiece &piece, HeadPart part) {
    const auto tag = static_cast<uint32_t>(part);
    bool isHidden = isWayTagged(piece.id, piece.style != 0 ? piece.style : plainStyleOf(piece.id, Layer::Over), tag);
    eachPattern(piece.id, [&](const PieceInfo &info) { isHidden = isHidden || isTagged(info, tag); });
    return isHidden;
}

Texture pictureOf(const ClothesPiece &piece) {
    return itemPicture(piece.id);
}

List<ClothesPiece> clothesFor(ClothesSlot slot, MadeFor wearer, List<ClothesPiece> room) {
    const ItemCatalog catalog;
    int32_t used = 0;
    for (uint32_t i = 0; i < catalog.size() && used < room.size(); i++) {
        const CatalogItem item = catalog.at(i);
        if (!isWearable(item) || slotOf(item.id) != slot) {
            continue;
        }
        const MadeFor madeFor = madeForOf(item);
        if (madeFor == wearer || madeFor == MadeFor::Anyone || wearer == MadeFor::Anyone) {
            room[used++] = {.id = item.id, .slot = slot, .madeFor = madeFor};
        }
    }
    if (used == 0) {
        /* A garment that the shops only have for the others stays out. */
        const auto isForOthers = [&](uint32_t id) {
            const CatalogItem item = catalog.find(id);
            const MadeFor madeFor = item.group == ItemGroup::Garment ? madeForOf(item) : MadeFor::Anyone;
            return wearer != MadeFor::Anyone && madeFor != MadeFor::Anyone && madeFor != wearer;
        };
        visitAllPieces([&](const PieceInfo &piece) {
            if (piece.slot == slot && used < room.size() && detail::disguisedPiece(piece) == 0 &&
                !isForOthers(piece.id)) {
                room[used++] = {.id = piece.id, .slot = slot};
            }
        });
    }
    return {room.begin(), used};
}

List<ClothesPiece> tattoosFor(TattooArea area, List<ClothesPiece> room) {
    const ItemCatalog catalog;
    int32_t used = 0;
    for (uint32_t i = 0; i < catalog.size() && used < room.size(); i++) {
        const CatalogItem item = catalog.at(i);
        const ClothesSlot slot = item.group == ItemGroup::Body ? slotOf(item.id) : ClothesSlot::None;
        if (slot != ClothesSlot::None && tattooAreaOf(item, slot) == area) {
            room[used++] = {.id = item.id, .slot = slot, .madeFor = madeForOf(item)};
        }
    }
    return {room.begin(), used};
}

bool isGarment(const ClothesPiece &piece) {
    return isGarmentPiece(piece, ItemCatalog());
}

ClothesPiece pieceOf(uint32_t id) {
    const ClothesSlot slot = slotOf(id);
    return slot == ClothesSlot::None ? ClothesPiece() : wornPieceOf({.id = id, .style = 0}, slot);
}

TattooArea tattooAreaOf(const ClothesPiece &piece) {
    return tattooAreaOf(ItemCatalog().find(piece.id), piece.slot);
}

ClothesPiece Clothes::pieceIn(ClothesSlot slot) const {
    ClothesPiece found;
    visitWorn(wearer_, [&](const StyledPiece &worn) {
        if (slotOf(worn.id) == slot) {
            found = wornPieceOf(worn, slot);
        }
        return static_cast<bool>(found);
    });
    return found;
}

List<ClothesPiece> Clothes::pieces(List<ClothesPiece> room) const {
    int32_t used = 0;
    visitWorn(wearer_, [&](const StyledPiece &worn) {
        if (used < room.size()) {
            room[used++] = wornPieceOf(worn, slotOf(worn.id));
        }
        return used == room.size();
    });
    return {room.begin(), used};
}

List<ClothesPiece> Clothes::garments(List<ClothesPiece> room) const {
    const ItemCatalog catalog;
    int32_t used = 0;
    for (const ClothesPiece &piece : pieces(room)) {
        if (isGarmentPiece(piece, catalog)) {
            room[used++] = piece;
        }
    }
    return {room.begin(), used};
}

MadeFor Clothes::madeFor() const {
    MadeFor result = MadeFor::Anyone;
    visitWorn(wearer_, [&](const StyledPiece &worn) {
        result = madeForOf(ItemCatalog().find(worn.id));
        return result != MadeFor::Anyone;
    });
    return result;
}

bool Clothes::isDressed() const {
    return !missingFrom(madeFor(), [this](ClothesSlot slot) { return static_cast<bool>(pieceIn(slot)); });
}

bool Clothes::isCoveredBy(const ClothesPiece &piece) const {
    const Layer layer = layerOf(piece.slot, [this](ClothesSlot slot) { return static_cast<bool>(pieceIn(slot)); });
    const uint32_t style = piece.style != 0 ? piece.style : plainStyleOf(piece.id, Layer::Alone);
    return layer == Layer::Over || !isWayTagged(piece.id, style, isOpenTag);
}

bool Clothes::change(List<const ClothesPiece> putOn, List<const ClothesSlot> takeOff, bool keepDressed) const {
    return tailor.start(wearer_, putOn, takeOff, keepDressed);
}

bool Clothes::strip() const {
    static ClothesPiece room[mostClothesOnPerson];
    static ClothesSlot slots[mostClothesOnPerson];
    int32_t count = 0;
    for (const ClothesPiece &piece : garments(room)) {
        if (count < mostClothesOnPerson) {
            slots[count++] = piece.slot;
        }
    }
    if (count == 0) {
        return false;
    }
    return tailor.start(wearer_, {}, {slots, count}, false);
}

ClothesPiece OwnArmour::piece() const {
    ClothesPiece found;
    const InventoryData *all = Inventory(owner_).data();
    if (!all) {
        return found;
    }
    const MadeFor worn = Clothes(owner_).madeFor();
    const MadeFor wearer = worn != MadeFor::Anyone ? worn : madeForOf(*all); /* who wears nothing has armour too */
    visitOwnArmour(*all, [&](const OwnedItem &item) {
        const ClothesPiece piece = pieceOf(itemOf(item));
        if (piece.madeFor == wearer && isBodyArmour(piece.id)) {
            found = piece;
        }
        return static_cast<bool>(found);
    });
    return found;
}

bool OwnArmour::give(const ClothesPiece &piece) const {
    const InventoryData *all = Inventory(owner_).data();
    bool isGiven = false;
    if (!all || piece.madeFor == MadeFor::Anyone || piece.madeFor != madeForOf(*all)) {
        return false;
    }
    visitWardrobe(*all, [&](const OwnedItem &holder) {
        InventoryChange change(owner_);
        change.add(piece.id, holder, armourInWardrobe);
        isGiven = change.commit();
    });
    return isGiven;
}

bool OwnArmour::markWorn(const ClothesPiece &piece) const {
    constexpr uint32_t dressed = 0xc2bb4afa; /* the reason that the game gives when it puts clothes on */
    const InventoryData *all = Inventory(owner_).data();
    bool isTheirs = false;
    if (!all || !piece) {
        return false;
    }
    visitOwnArmour(*all, [&](const OwnedItem &item) {
        isTheirs = itemOf(item) == piece.id;
        if (isTheirs) {
            setInUse(*all, item, true, dressed);
        }
        return isTheirs;
    });
    return isTheirs;
}

bool Clothes::renew() const {
    return tailor.renew(wearer_);
}

bool Clothes::isRenewed() {
    return tailor.isRenewed();
}

bool Clothes::isChanging() {
    return tailor.isBusy();
}

void updateClothes() {
    tailor.update();
}

void resetClothes() {
    tailor.reset();
}

void stopClothes() {
    tailor.stop();
}

} // namespace ol
