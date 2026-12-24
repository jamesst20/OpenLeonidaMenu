#pragma once

#include "ol/entity.hpp"
#include "ol/hash.hpp"
#include "ol/native.hpp"

/* What people wear, piece by piece: clothes, and also hair and tattoos. `Outfit` changes all of it at once. */

namespace ol {

/* Where a piece goes. The game has many more: these are the ones that a player may want to change. */
enum class ClothesSlot : uint32_t {
    None = 0,

    /* Tops */
    TShirts = textKeyOf("tshirts"),
    TankTops = textKeyOf("tanktops"),
    CropTops = textKeyOf("bras"),
    Corsets = 0x96b79275,
    BaseTops = textKeyOf("basetops"),
    Shirts = textKeyOf("shirts"),
    Sweatshirts = textKeyOf("sweatshirts"),
    Hoodies = textKeyOf("hoodies"),
    Jackets = textKeyOf("jackets"),
    Gilets = textKeyOf("gilets"),
    BodyArmour = textKeyOf("armortorso"),

    /* Bottoms */
    Trousers = textKeyOf("pants"),
    Shorts = textKeyOf("shorts"),
    Skirts = textKeyOf("skirts"),
    BaseBottoms = textKeyOf("basebottoms"),

    /* In one piece */
    Dresses = textKeyOf("dress"),
    Overalls = textKeyOf("fullbody"),
    Swimsuits = textKeyOf("swimsuit"),
    Costumes = textKeyOf("costume"),

    /* Feet */
    Shoes = textKeyOf("shoes"),
    Boots = textKeyOf("boots"),
    Socks = textKeyOf("socks"),

    /* Head */
    Hats = textKeyOf("hats"),
    Helmets = textKeyOf("helmets"),
    Masks = textKeyOf("masks"),
    FaceCloths = 0xbf718b3a,
    Headbands = textKeyOf("bandanas"),
    Headphones = textKeyOf("headphones"),
    Goggles = textKeyOf("goggles"),
    Sunglasses = textKeyOf("shades"),
    Glasses = 0xaa762282,

    /* Other accessories */
    Gloves = textKeyOf("gloves"),
    Watches = textKeyOf("watches"),
    Bracelets = textKeyOf("bracelets"),
    LeftBracelets = textKeyOf("braceletleft"),
    Rings = textKeyOf("rings"),
    Necklaces = textKeyOf("necklaces"),
    Earrings = textKeyOf("piercings"),
    LobePiercings = 0xcc2298f7,
    LeftEarPiercings = 0x3f69bb8e,
    RightEarPiercings = 0x93d0787e,
    NosePiercings = 0xdf1e409b,
    LipPiercings = 0x0f327cc6,
    LeftBrowPiercings = 0xc003799b,
    RightBrowPiercings = 0x5c2426fa,
    Grillz = 0xb1b19590,

    /* Hair */
    Hair = textKeyOf("hair"),
    HairColour = textKeyOf("haircolor"),
    Beard = textKeyOf("beard"),
    BeardColour = textKeyOf("beardcolor"),
    Moustache = textKeyOf("mustache"),
    MoustacheColour = textKeyOf("mustachecolor"),
    ChinBeard = textKeyOf("chin"),
    ChinColour = textKeyOf("chincolor"),
    Chops = textKeyOf("chops"),
    ChopsColour = textKeyOf("chopscolor"),
    Stubble = textKeyOf("stubble"),
    StubbleColour = textKeyOf("stubblecolor"),
    Brows = textKeyOf("brows"),
    BrowsColour = textKeyOf("browscolor"),
    ChestHair = textKeyOf("chesthair"),

    /* Face and nails */
    Eyes = textKeyOf("eyes"),
    Lashes = textKeyOf("lashes"),
    FullMakeup = textKeyOf("makeupfacefull"),
    Blush = textKeyOf("makeupblush"),
    Eyeliner = textKeyOf("makeupeyeliner"),
    Eyeshadow = textKeyOf("makeupeyeshadow"),
    Lipstick = textKeyOf("makeuplipstick"),
    BrowMakeup = textKeyOf("makeupbrows"),
    Fingernails = textKeyOf("fingernails"),
    Toenails = textKeyOf("toenails"),
};

enum class TattooArea : uint8_t {
    None,
    Head,
    Neck,
    Chest,
    Stomach,
    Back,
    LeftArm,
    RightArm,
    Hands,
    LeftLeg,
    RightLeg,
    Other,
};

enum class MadeFor : uint8_t { Anyone, Men, Women };

struct ClothesPiece {
    uint32_t id = 0;
    ClothesSlot slot = ClothesSlot::None;
    uint32_t style = 0; /* one of several ways to wear it, or 0 for the usual one */
    MadeFor madeFor = MadeFor::Anyone;

    /* Whether there is one. */
    explicit constexpr operator bool() const { return id != 0; }

    friend constexpr bool operator==(const ClothesPiece &a, const ClothesPiece &b) { return a.id == b.id; }
};

/* Enough room for what men or women can have in any slot, for all tattoos of any area, and for everything on one
 * person. */
inline constexpr int32_t mostClothesInSlot = 500;
inline constexpr int32_t mostClothesOnPerson = 192;

/* What it is, such as a kind of cap, or nullptr. In the player's language; do not keep it, like any gameText. */
const char *nameOf(const ClothesPiece &piece);

/* What sets pieces of the same name apart, or nullptr. */
const char *colourOf(const ClothesPiece &piece);

/* All that the game's shops have for a slot and for men or women, in `room`, or else everything in the game that goes
 * there, which has no names. Returns what was used of the room. This goes through all items of the game, so do it when
 * a page opens and not in every frame. */
List<ClothesPiece> clothesFor(ClothesSlot slot, MadeFor wearer, List<ClothesPiece> room);

/* The same for tattoos, which have a slot for each place on the body. */
List<ClothesPiece> tattoosFor(TattooArea area, List<ClothesPiece> room);

/* A piece by its id, such as one that was saved, or an empty one. */
ClothesPiece pieceOf(uint32_t id);

/* Where a tattoo is, or None for everything else. */
TattooArea tattooAreaOf(const ClothesPiece &piece);

/* What somebody wears. Get it with person.clothes(). */
class Clothes {
  public:
    explicit constexpr Clothes(const Entity &wearer) : wearer_(wearer) {}

    /* What is in a slot, or an empty one. */
    [[nodiscard]] ClothesPiece pieceIn(ClothesSlot slot) const;

    /* All of it, with what is not for sale. */
    List<ClothesPiece> pieces(List<ClothesPiece> room) const;

    /* Whether they wear clothes for men or for women. */
    [[nodiscard]] MadeFor madeFor() const;

    /* Takes off what is in some slots and puts on some pieces, which also replace what is in their slots. Whoever would
     * be left without clothes gets some. This takes some frames. Returns false when the last change is still on its
     * way, or when the game refuses this one. */
    bool change(List<const ClothesPiece> putOn, List<const ClothesSlot> takeOff) const;

    bool putOn(const ClothesPiece &piece) const { return change({&piece, 1}, {}); }
    bool takeOff(ClothesSlot slot) const { return change({}, {&slot, 1}); }

    /* Whether the last change of anybody's clothes is still on its way. */
    static bool isChanging();

    static constexpr auto needs =
        listOf<natives::outfitDraftCreate, natives::outfitDraftCopy, natives::outfitDraftAdd,
               natives::outfitDraftRemove, natives::outfitDraftFree, natives::outfitLoaded, natives::pedWear,
               addresses::outfitDrafts, addresses::outfitDraftLoad, addresses::outfitPieces, addresses::outfitPieceFind,
               addresses::personLook, addresses::itemCatalog, addresses::entityObject>;

  private:
    Entity wearer_;
};

} // namespace ol
