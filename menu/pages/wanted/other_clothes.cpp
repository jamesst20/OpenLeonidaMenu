#include "wanted/other_clothes.hpp"

#include "common/fixed_list.hpp"
#include "common/police_sight.hpp"
#include "misc/mission_list.hpp"
#include "self/body_sliders.hpp"
#include "self/dresser.hpp"
#include "self/others_dresser.hpp"

using namespace ol;

namespace {

bool withPartner = false;
constexpr const OffsetId *partnerNeeds = needs<nearbyNeeds, missionNeeds>;

/* --- What the police know -------------------------------------------------------------------- */

/* Whether the police, or a witness who called them, would know somebody by a garment. The game compares what covers the
 * head, the face and the body, but no shoes. */
bool isKnownToPolice(const Person &person, const ClothesPiece &garment) {
    constexpr uint32_t policeOfThisArea = 0;
    constexpr bool seenByPolice = true;
    constexpr bool seenByWitnesses = true;
    constexpr bool onlyNearby = false;
    return menu::natives::policeKnowGarment.call<float>(person, garment.id, policeOfThisArea, seenByPolice, 0,
                                                        seenByWitnesses, onlyNearby) >= 1.0F;
}

/* The other one of the two characters of the story when they are with the player, or nobody. */
Person partnerNearby() {
    constexpr float radius = 50.0F; /* metres */
    static Person found;
    found = {};
    if (isPlayerCharacter()) {
        eachNear(EntityKind::Person, radius, [](const Entity &entity) {
            const int32_t character = characterOf(entity.model());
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
    /* A garment that the police know, and what is worn instead. */
    struct Swap {
        Person wearer;
        uint64_t model = 0;
        ClothesPiece known;
        ClothesPiece other;

        [[nodiscard]] bool isFor(const Person &person) const { return wearer == person && model == person.model(); }
    };

    using Swaps = FixedList<Swap, 24>;

    static void addKnown(Swaps &swaps, const Person &person);
    static ClothesPiece otherThan(const Swap &swap);

    /* Returns whether anybody gets something. */
    bool wear(ClothesPiece Swap::*wanted) const;
    void dress(const Person &person, ClothesPiece Swap::*wanted) const;

    Swaps swaps_;
    int32_t looked_ = 0; /* how many of them have been looked for */
    bool isWorn_ = false;
};

void OtherClothes::addKnown(Swaps &swaps, const Person &person) {
    static ClothesPiece room[mostClothesOnPerson];
    for (const ClothesPiece &garment : person.clothes().garments(room)) {
        if (isKnownToPolice(person, garment)) {
            swaps.add({.wearer = person, .model = person.model(), .known = garment, .other = {}});
        }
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
        showProblem("The police do not know these clothes.");
        return;
    }
    swaps_ = known;
    looked_ = 0;
    isWorn_ = false;
}

/* Something for the same place on the body, so that it goes with the rest. It looks different when there is such a
 * piece, and never leaves somebody bare. Empty when there is nothing. */
ClothesPiece OtherClothes::otherThan(const Swap &swap) {
    static ClothesPiece room[mostClothesInSlot];
    const Clothes clothes = swap.wearer.clothes();
    const List<ClothesPiece> pieces = clothesFor(swap.known.slot, fitOf(swap.wearer), room);
    const int32_t first = pieces.size() > 0 ? randomBelow(pieces.size()) : 0;
    const uint32_t avoided = shadesToAvoid(swap.known);
    ClothesPiece similar;
    for (int32_t i = 0; i < pieces.size(); i++) {
        const ClothesPiece &piece = pieces[(first + i) % pieces.size()];
        const bool isBest = looksDifferent(piece, avoided);
        if ((similar && !isBest) || piece == swap.known || isKnownToPolice(swap.wearer, piece) ||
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
    if (swap.wearer && swap.isFor(swap.wearer)) {
        swap.other = otherThan(swap);
    }
    showWorking();
    if (looked_ < swaps_.size()) {
        return;
    }
    isWorn_ = wear(&Swap::other);
    if (!isWorn_) {
        showProblem("There is nothing else to wear.");
    }
}

void OtherClothes::undo() {
    if (!isWorn_ || !wear(&Swap::known)) {
        showProblem("There is nothing to undo.");
    }
    isWorn_ = false;
}

bool OtherClothes::wear(ClothesPiece Swap::*wanted) const {
    bool isAnyDressed = false;
    Person last;
    for (const Swap &swap : swaps_) {
        if (!swap.other || !swap.wearer || !swap.isFor(swap.wearer)) {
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
        if (swap.other && swap.isFor(person)) {
            putOn(person, swap.*wanted); /* the last wish for a slot counts */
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

constexpr auto policeNeeds = listOf<policeSightNeeds, menu::natives::policeKnowGarment>;

constexpr Item items[] = {
    Action("Change into other clothes", [] { otherClothes.start(); })
        .foundBy("outfit disguise hide")
        .needs(needs<Clothes::needs, policeNeeds>)
        .disabledFor([]() -> const char * { return isSeen ? "The police see you" : nullptr; })
        .about("Replaces what the police know you by; get out of their sight first"),
    Toggle("My partner too", withPartner)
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
