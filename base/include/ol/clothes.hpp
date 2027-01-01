#pragma once

#include "ol/entity.hpp"
#include "ol/hash.hpp"
#include "ol/menu.hpp"
#include "ol/native.hpp"
#include "ol/outfit.hpp"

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
    ArmourArms = textKeyOf("armorarm"),
    Vests = textKeyOf("vests"),
    Coats = textKeyOf("coats"),

    /* Bottoms */
    Trousers = textKeyOf("pants"),
    Shorts = textKeyOf("shorts"),
    Skirts = textKeyOf("skirts"),
    BaseBottoms = textKeyOf("basebottoms"),
    ArmourLegs = textKeyOf("armorleg"),
    Undies = textKeyOf("undies"),
    Underwear = textKeyOf("underwear"),

    /* In one piece */
    Dresses = textKeyOf("dress"),
    Overalls = textKeyOf("fullbody"),
    Swimsuits = textKeyOf("swimsuit"),
    Costumes = textKeyOf("costume"),
    Bodysuit = textKeyOf("bodysuit"),
    Lingerie = textKeyOf("lingerie"),
    Towel = textKeyOf("towel"),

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
    Anklets = textKeyOf("anklets"),
    Aprons = textKeyOf("aprons"),
    BackPacks = textKeyOf("backpacks"),
    Badges = textKeyOf("badges"),
    BagStraps = textKeyOf("bagstraps"),
    Camera = textKeyOf("camera"),
    Cape = textKeyOf("cape"),
    GunStraps = textKeyOf("gunstraps"),
    HolstersLeg = textKeyOf("holstersleg"),
    Lights = textKeyOf("lights"),
    Medical = textKeyOf("medical"),
    Slings = textKeyOf("slings"),
    Suspenders = textKeyOf("suspenders"),
    Tapes = textKeyOf("tapes"),
    Wigs = textKeyOf("wigs"),
    Neckwear = textKeyOf("neckwear"),
    HairAccessories = textKeyOf("hairaccessories"),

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

/* The colours that the game sorts garments by. */
enum class ClothesColour : uint32_t {
    Unknown = 0,
    Black = textKeyOf("black"),
    Grey = textKeyOf("grey"),
    HeatherGrey = textKeyOf("heather_grey"),
    White = textKeyOf("white"),
    Silver = textKeyOf("silver"),
    Cream = textKeyOf("cream"),
    Beige = textKeyOf("beige"),
    Khaki = textKeyOf("khaki"),
    Brown = textKeyOf("brown"),
    Olive = textKeyOf("olive"),
    Green = textKeyOf("green"),
    Blue = textKeyOf("blue"),
    Navy = textKeyOf("navy"),
    Purple = textKeyOf("purple"),
    Pink = textKeyOf("pink"),
    Red = textKeyOf("red"),
    Orange = textKeyOf("orange"),
    Yellow = textKeyOf("yellow"),
    Gold = textKeyOf("gold"),
};

/* What a garment can hide of a head. */
enum class HeadPart : uint32_t {
    Hair = textKeyOf("hair_concealed"),
    Eyes = textKeyOf("eyes_concealed"),
    Face = textKeyOf("face_concealed"),
};

struct ClothesPiece {
    uint32_t id = 0;
    ClothesSlot slot = ClothesSlot::None;
    uint32_t style = 0; /* one of several ways to wear it, or 0 for one that looks right and covers the body */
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

/* What most of it looks like, the same in every language. Unknown for about one garment in ten. */
ClothesColour mainColourOf(const ClothesPiece &piece);

/* The same, but a garment without one gets the main colour of most garments that share its colourOf text. Still Unknown
 * for most that no shop has. This goes through all items of the game, so do not do it in every frame. */
ClothesColour likelyColourOf(const ClothesPiece &piece);

/* Whether nobody can see a part of the head behind a piece, in the way that it is worn. */
bool hides(const ClothesPiece &piece, HeadPart part);

/* The picture that the game shows for it in a shop. Hair, piercings, grillz and some tattoos have one, others none. */
Texture pictureOf(const ClothesPiece &piece);

/* Whether a bottom in this slot stays on with these shoes. The game takes every one off for motocross boots, and all
 * but shorts and skirts for knee-high ones. */
bool goesWith(const ClothesPiece &shoes, ClothesSlot bottom);

/* All that the game's shops have for a slot and for men or women, in `room`, or else everything in the game that goes
 * there, which has no names. Returns what was used of the room. This goes through all items of the game, so do it when
 * a page opens and not in every frame. */
List<ClothesPiece> clothesFor(ClothesSlot slot, MadeFor wearer, List<ClothesPiece> room);

/* The same for tattoos, which have a slot for each place on the body. */
List<ClothesPiece> tattoosFor(TattooArea area, List<ClothesPiece> room);

/* Whether it is a garment or an accessory, and not hair, make-up, a tattoo or a part of the body. This also goes for
 * what only others wear and no shop has. */
bool isGarment(const ClothesPiece &piece);

/* A piece by its id, such as one that was saved, or an empty one. */
ClothesPiece pieceOf(uint32_t id);

/* Everything in an outfit that is loaded, whoever it is for. */
List<ClothesPiece> piecesOf(const Outfit &outfit, List<ClothesPiece> room);

inline constexpr auto outfitPiecesNeeds =
    listOf<outfitNeeds, addresses::outfitsLoaded, addresses::outfitsLoadedLock, addresses::lockEnter,
           addresses::lockLeave, addresses::outfitPieces, addresses::outfitPieceFind>;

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

    /* What they wear that is a garment or an accessory, without hair, make-up, tattoos and so on. */
    List<ClothesPiece> garments(List<ClothesPiece> room) const;

    /* Whether they wear clothes for men or for women. */
    [[nodiscard]] MadeFor madeFor() const;

    /* Whether they wear enough to go out. False too for clothes in slots that this file does not have. */
    [[nodiscard]] bool isDressed() const;

    /* Whether they would be covered in a piece. False for one that is always open, unless they wear something under it.
     */
    [[nodiscard]] bool isCoveredBy(const ClothesPiece &piece) const;

    /* Takes off what is in some slots and puts on some pieces, which also replace what is in their slots. The pieces of
     * one change stay together, such as a shirt and a jacket. With `keepDressed`, whoever is dressed gets some clothes
     * instead of being left without. What does not go with a new piece then makes room, and gets something in its place
     * that does. This takes some frames. For a piece that the game refuses, the old one stays on. Returns false when
     * nothing is left, or when the last change is still on its way. */
    bool change(List<const ClothesPiece> putOn, List<const ClothesSlot> takeOff, bool keepDressed = true) const;

    bool putOn(const ClothesPiece &piece, bool keepDressed = true) const {
        return change({&piece, 1}, {}, keepDressed);
    }
    bool takeOff(ClothesSlot slot, bool keepDressed = true) const { return change({}, {&slot, 1}, keepDressed); }

    /* Takes off all clothes and accessories, without putting anything back on. */
    bool strip() const;

    /* Puts on again what they wear, so that the game makes it anew, such as after a Disguise. This takes some frames.
     * Returns false when another change is still on its way. */
    bool renew() const;

    /* Whether the last renew() worked. Otherwise it shows after the next change of clothes. */
    static bool isRenewed();

    /* Whether the last change of anybody's clothes is still on its way. It is until they have them on. */
    static bool isChanging();

    static constexpr auto needs =
        listOf<natives::outfitDraftCreate, natives::outfitDraftCopy, natives::outfitDraftAdd,
               natives::outfitDraftRemove, natives::outfitDraftFree, natives::outfitLoaded, natives::pedWear,
               addresses::outfitDrafts, addresses::outfitDraftLoad, addresses::outfitPieces, addresses::outfitPieceFind,
               addresses::outfitClashes, addresses::personLook, addresses::itemCatalog, addresses::entityObject>;

  private:
    Entity wearer_;
};

/* The body armour in the wardrobe of a character. In the inventory of the game a player can take off only this, and
 * only while the game knows that it is worn. */
class OwnArmour {
  public:
    explicit constexpr OwnArmour(const Entity &owner) : owner_(owner) {}

    /* The one that the game puts on them, or an empty one when they have none that fits what they wear. */
    [[nodiscard]] ClothesPiece piece() const;

    /* Puts one into their wardrobe, without a message. It is there some frames later. Returns false when the game
     * refuses, for everybody without a wardrobe, and for a piece that is not made for the character. */
    bool give(const ClothesPiece &piece) const;

    /* Tells the game that they wear a piece of theirs. Returns false when it is not theirs. */
    bool markWorn(const ClothesPiece &piece) const;

    static constexpr auto needs =
        listOf<natives::inventoryChangeBegin, natives::inventoryChangeAdd, natives::inventoryChangeCommit,
               natives::inventoryUseItem, addresses::inventoryOf, addresses::noRequest, addresses::outfitPieces,
               addresses::outfitPieceFind, addresses::personLook, addresses::itemCatalog, addresses::entityObject>;

  private:
    Entity owner_;
};

} // namespace ol
