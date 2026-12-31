#include "wanted/other_clothes.hpp"

#include "common/fixed_list.hpp"
#include "common/police_sight.hpp"
#include "misc/mission_list.hpp"
#include "self/body_sliders.hpp"
#include "self/dresser.hpp"
#include "self/others_dresser.hpp"
#include "self/story_role.hpp"

using namespace ol;

namespace {

bool withPartner = false;
constexpr const OffsetId *partnerNeeds = needs<nearbyNeeds, missionNeeds>;

/* --- What the police know -------------------------------------------------------------------- */

constexpr uint32_t policeOfThisArea = 0;
constexpr bool seenByPolice = true;
constexpr bool seenByWitnesses = true;
constexpr bool onlyNearby = false;

/* Whether the police, or a witness who called them, would know somebody by a garment. The game compares what covers the
 * head, the face and the body, but no shoes. */
bool isKnownToPolice(const Person &person, const ClothesPiece &garment) {
    return menu::natives::policeKnowGarment.call<float>(person, garment.id, policeOfThisArea, seenByPolice, 0,
                                                        seenByWitnesses, onlyNearby) >= 1.0F;
}

/* The same for the face. It is not known any more behind both a hat and glasses that the police have not seen. A mask
 * does not help: the game always takes somebody whose face is hidden for the one they look for. */
bool isFaceKnownToPolice(const Person &person) {
    constexpr uint32_t known = 3;
    return menu::natives::policeKnowFace.call<uint32_t>(person, policeOfThisArea, seenByPolice, 0, seenByWitnesses,
                                                        onlyNearby) == known;
}

/* The other one of the two characters of the story when they are with the player, or nobody. */
Person partnerNearby() {
    constexpr float radius = 50.0F; /* metres */
    static Person found;
    found = {};
    if (isPlayerCharacter()) {
        eachNear(EntityKind::Person, radius, [](const Entity &entity) {
            const int32_t character = characterOf(storyModelOf(entity.asPerson()));
            if (character != noCharacter && character != playerCharacter() && entity.asPerson().isAlive()) {
                found = entity.asPerson();
            }
        });
    }
    return found;
}

/* --- What looks different -------------------------------------------------------------------- */

/* What a colour looks like from afar. */
namespace shade {
constexpr uint32_t light = 1U << 0U;
constexpr uint32_t dark = 1U << 1U;
constexpr uint32_t earth = 1U << 2U;
constexpr uint32_t green = 1U << 3U;
constexpr uint32_t blue = 1U << 4U;
constexpr uint32_t red = 1U << 5U;
constexpr uint32_t yellow = 1U << 6U;
} // namespace shade

/* 0 for a garment without a colour, or of many. */
uint32_t shadesOf(ClothesColour colour) {
    switch (colour) {
    case ClothesColour::White:
    case ClothesColour::Silver:
        return shade::light;
    case ClothesColour::Grey:
    case ClothesColour::HeatherGrey:
        return shade::light | shade::dark;
    case ClothesColour::Cream:
    case ClothesColour::Beige:
    case ClothesColour::Khaki:
        return shade::light | shade::earth;
    case ClothesColour::Black:
        return shade::dark;
    case ClothesColour::Navy:
        return shade::dark | shade::blue;
    case ClothesColour::Brown:
        return shade::earth;
    case ClothesColour::Olive:
        return shade::earth | shade::green;
    case ClothesColour::Green:
        return shade::green;
    case ClothesColour::Blue:
        return shade::blue;
    case ClothesColour::Purple:
        return shade::blue | shade::red;
    case ClothesColour::Pink:
    case ClothesColour::Red:
        return shade::red;
    case ClothesColour::Orange:
        return shade::red | shade::yellow;
    case ClothesColour::Yellow:
    case ClothesColour::Gold:
        return shade::yellow;
    default:
        return 0;
    }
}

/* What something else should not look like. A garment without a colour can be anything, but most are plain. */
uint32_t shadesToAvoid(const ClothesPiece &worn) {
    const uint32_t shades = shadesOf(likelyColourOf(worn));
    return shades != 0 ? shades : shade::light | shade::dark | shade::earth;
}

bool looksDifferent(const ClothesPiece &piece, uint32_t avoided) {
    const uint32_t shades = shadesOf(mainColourOf(piece));
    return shades != 0 && (shades & avoided) == 0;
}

/* --- What is on a head ----------------------------------------------------------------------- */

/* As the game groups them when it compares somebody with a description. */
bool isHat(ClothesSlot slot) {
    return slot == ClothesSlot::Hats || slot == ClothesSlot::Helmets || slot == ClothesSlot::Headbands;
}

bool isGlasses(ClothesSlot slot) {
    return slot == ClothesSlot::Sunglasses || slot == ClothesSlot::Glasses || slot == ClothesSlot::Goggles;
}

bool isMask(const ClothesPiece &piece) {
    const bool isOnFace = piece.slot == ClothesSlot::Masks || piece.slot == ClothesSlot::FaceCloths;
    return isOnFace && hides(piece, HeadPart::Face);
}

/* --- Other clothes --------------------------------------------------------------------------- */

class OtherClothes {
  public:
    void start();
    void undo();

    /* Going through the shops takes long, so there is one garment in each frame. */
    void frame();

    /* After the game has unloaded everything by itself. */
    void forget() { *this = {}; }

    /* Stops looking. What is worn already stays. */
    void cancel() { looked_ = swaps_.size(); }

  private:
    /* What somebody wears in a slot before and after the change. An empty one is nothing. */
    struct Swap {
        Person wearer;
        uint64_t model = 0;
        ClothesSlot slot = ClothesSlot::None;
        ClothesPiece before;
        ClothesPiece after;
        bool isTakenOff = false; /* without anything instead */

        [[nodiscard]] bool isFor(const Person &person) const { return wearer == person && model == person.model(); }
        [[nodiscard]] bool isChange() const { return before != after; }
    };

    using Swaps = FixedList<Swap, 24>;

    static void addKnown(Swaps &swaps, const Person &person);
    static ClothesPiece otherFor(const Swap &swap);

    /* Returns whether anybody gets something. */
    bool wear(ClothesPiece Swap::*wanted) const;
    void dress(const Person &person, ClothesPiece Swap::*wanted) const;

    Swaps swaps_;
    int32_t looked_ = 0; /* how many of them have been looked for */
    bool isWorn_ = false;
};

void OtherClothes::addKnown(Swaps &swaps, const Person &person) {
    static ClothesPiece room[mostClothesOnPerson];
    const bool isFaceKnown = isFaceKnownToPolice(person);
    bool hasHat = false;
    bool hasGlasses = false;
    const auto add = [&](ClothesSlot slot, const ClothesPiece &worn, bool isTakenOff) {
        swaps.add({
            .wearer = person,
            .model = person.model(),
            .slot = slot,
            .before = worn,
            .after = isTakenOff ? ClothesPiece() : worn,
            .isTakenOff = isTakenOff,
        });
    };
    for (const ClothesPiece &garment : person.clothes().garments(room)) {
        hasHat = hasHat || isHat(garment.slot);
        hasGlasses = hasGlasses || isGlasses(garment.slot);
        const bool isInTheWay = isFaceKnown && isMask(garment);
        if (isInTheWay || isKnownToPolice(person, garment)) {
            add(garment.slot, garment, isInTheWay);
        }
    }
    if (isFaceKnown && !hasHat) {
        add(ClothesSlot::Hats, {}, false);
    }
    if (isFaceKnown && !hasGlasses) {
        add(ClothesSlot::Sunglasses, {}, false);
    }
}

void OtherClothes::start() {
    const Player player = Player::current();
    if (isSeenByPolice(player)) {
        showProblem("The police see you. Get out of their sight first.");
        return;
    }
    Swaps known;
    addKnown(known, player);
    if (withPartner && areKnown(partnerNeeds) && !isAnyMissionRunning()) {
        if (const Person partner = partnerNearby()) {
            addKnown(known, partner);
        }
    }
    if (known.isEmpty()) {
        showProblem("The police know neither your face nor your clothes.");
        return;
    }
    swaps_ = known;
    looked_ = 0;
    isWorn_ = false;
}

/* Something for the same place on the body, so that it goes with the rest. It looks different when there is such a
 * piece, and never leaves somebody bare. Empty when there is nothing. */
ClothesPiece OtherClothes::otherFor(const Swap &swap) {
    static ClothesPiece room[mostClothesInSlot];
    const Clothes clothes = swap.wearer.clothes();
    const List<ClothesPiece> pieces = clothesFor(swap.slot, fitOf(swap.wearer), room);
    const int32_t first = pieces.size() > 0 ? randomBelow(pieces.size()) : 0;
    const uint32_t avoided = swap.before ? shadesToAvoid(swap.before) : 0;
    ClothesPiece similar;
    for (int32_t i = 0; i < pieces.size(); i++) {
        const ClothesPiece &piece = pieces[(first + i) % pieces.size()];
        const bool isBest = !swap.before || looksDifferent(piece, avoided);
        if ((similar && !isBest) || piece == swap.before || isKnownToPolice(swap.wearer, piece) ||
            !clothes.isCoveredBy(piece)) {
            continue;
        }
        if (isBest) {
            return piece;
        }
        similar = piece;
    }
    return similar;
}

void OtherClothes::frame() {
    if (looked_ == swaps_.size()) {
        return;
    }
    Swap &swap = swaps_[looked_++];
    if (!swap.isTakenOff && swap.wearer && swap.isFor(swap.wearer)) {
        if (const ClothesPiece other = otherFor(swap)) {
            swap.after = other;
        }
    }
    showWorking();
    if (looked_ < swaps_.size()) {
        return;
    }
    isWorn_ = wear(&Swap::after);
    if (!isWorn_) {
        showProblem("There is nothing else to wear.");
    }
}

void OtherClothes::undo() {
    if (!isWorn_ || !wear(&Swap::before)) {
        showProblem("There is nothing to undo.");
    }
    isWorn_ = false;
}

bool OtherClothes::wear(ClothesPiece Swap::*wanted) const {
    bool isAnyDressed = false;
    Person last;
    for (const Swap &swap : swaps_) {
        if (!swap.isChange() || !swap.wearer || !swap.isFor(swap.wearer)) {
            continue;
        }
        isAnyDressed = true;
        if (swap.wearer != last) { /* the garments of one person are next to each other */
            last = swap.wearer;
            dress(last, wanted);
        }
    }
    return isAnyDressed;
}

void putOn(const Person &person, const ClothesPiece &piece) {
    if (person == Player::current()) {
        dresser.putOn(piece);
    } else {
        othersDresser.putOn(person, piece);
    }
}

void takeOff(const Person &person, ClothesSlot slot) {
    if (person == Player::current()) {
        dresser.takeOff(slot);
    } else {
        othersDresser.clear(person, {.id = 0, .slot = slot});
    }
}

/* A new shirt would take the place of overalls or a jacket over it, unless they are put on again with it. */
bool isPushedOff(ClothesSlot slot) {
    constexpr ClothesSlot slots[] = {
        ClothesSlot::TShirts,  ClothesSlot::TankTops, ClothesSlot::CropTops,    ClothesSlot::Corsets,
        ClothesSlot::Shirts,   ClothesSlot::Hoodies,  ClothesSlot::Sweatshirts, ClothesSlot::Jackets,
        ClothesSlot::Trousers, ClothesSlot::Shorts,   ClothesSlot::Skirts,      ClothesSlot::BaseBottoms,
        ClothesSlot::Dresses,  ClothesSlot::Overalls, ClothesSlot::Swimsuits,   ClothesSlot::Costumes,
    };
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesSlot other : slots) {
        if (other == slot) {
            return true;
        }
    }
    return false;
}

void OtherClothes::dress(const Person &person, ClothesPiece Swap::*wanted) const {
    static ClothesPiece room[mostClothesOnPerson];
    for (const ClothesPiece &worn : person.clothes().garments(room)) {
        if (isPushedOff(worn.slot)) {
            putOn(person, worn);
        }
    }
    for (const Swap &swap : swaps_) {
        if (!swap.isChange() || !swap.isFor(person)) {
            continue;
        }
        if (const ClothesPiece piece = swap.*wanted) {
            putOn(person, piece); /* the last wish for a slot counts */
        } else {
            takeOff(person, swap.slot);
        }
    }
}

OtherClothes otherClothes;

/* --- The rows -------------------------------------------------------------------------------- */

bool isSeen = false;

void frame() {
    isSeen = isMenuOpen() && isSeenByPolice(Player::current());
    otherClothes.frame();
}

constexpr auto policeNeeds = listOf<policeSightNeeds, menu::natives::policeKnowGarment, menu::natives::policeKnowFace>;

constexpr Item items[] = {
    Action("Change into other clothes", [] { otherClothes.start(); })
        .foundBy("outfit disguise hide face hat sunglasses")
        .needs(needs<Clothes::needs, policeNeeds>)
        .disabledFor([]() -> const char * { return isSeen ? "The police see you" : nullptr; })
        .about("For clothes that the police know; a hat and sunglasses hide a known face"),
    Toggle("Include my partner too", withPartner)
        .partOf([] { return true; }) /* always there, but it belongs to the row above */
        .needs(needs<Clothes::needs, policeNeeds, nearbyNeeds, missionNeeds>)
        .about("Also dresses Lucia or Jason within 50 m, but not during a mission"),
    Action("Wear the old clothes again", [] { otherClothes.undo(); })
        .foundBy("undo")
        .needs(needs<Clothes::needs>)
        .about("Gives back what the last change took off, also to your partner"),
};

constexpr Setting settings[] = {
    {"other_clothes_for_partner", withPartner, false},
};

} // namespace

const Rows otherClothesRows = items;

const Feature otherClothesFeature = {
    .settings = settings,
    .init = [] { otherClothes.forget(); },
    .frame = frame,
    .stop =
        [] {
            otherClothes.cancel();
            return true;
        },
};
