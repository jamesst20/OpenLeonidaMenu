#include "self/wardrobe.hpp"

#include "bodyguard/bodyguard.hpp"
#include "bodyguard/lookalike.hpp"
#include "common/slot_changes.hpp"
#include "common/slot_names.hpp"
#include "misc/misc.hpp"
#include "self/body_sliders.hpp"
#include "self/dresser.hpp"
#include "self/face_editor.hpp"
#include "self/fitting.hpp"
#include "self/others_dresser.hpp"
#include "self/shelf.hpp"
#include "who/who.hpp"

using namespace ol;

namespace {

bool isInWardrobe(const ClothesPiece &piece);

/* Whose clothes can be taken off without others in their place. */
enum class Emptied : uint8_t { Always, ByMen, Never };

struct Slot {
    const char *label = "";
    ClothesSlot slot = ClothesSlot::None;
    Emptied emptied = Emptied::Always;
    MadeFor madeFor = MadeFor::Anyone;
};

/* The game has no names for what goes in these, so they are only numbers. */
struct NumberedSlot {
    const char *label = "";
    ClothesSlot slot = ClothesSlot::None;
    Emptied emptied = Emptied::Always;
};

/* A single piece that no shop has, from the characters' own outfits in the story. It has no name either. */
struct StoryPiece {
    const char *label = "";
    uint32_t id = 0;
    MadeFor madeFor = MadeFor::Anyone;
    const char *about = nullptr;
};

// NOLINTBEGIN(modernize-use-designated-initializers): tables in the order of Slot
constexpr Slot hair[] = {
    {"Hair styles", ClothesSlot::Hair},
    {"Hair colour", ClothesSlot::HairColour, Emptied::Never},
    {"Beard colour", ClothesSlot::BeardColour, Emptied::Never},
    {"Moustache colour", ClothesSlot::MoustacheColour, Emptied::Never},
    {"Chin colour", ClothesSlot::ChinColour, Emptied::Never},
    {"Chops colour", ClothesSlot::ChopsColour, Emptied::Never},
    {"Stubble colour", ClothesSlot::StubbleColour, Emptied::Never},
    {"Chest hair", ClothesSlot::ChestHair, Emptied::Never, MadeFor::Men},
};

constexpr Slot face[] = {
    {"Fingernails", ClothesSlot::Fingernails},
    {"Toenails", ClothesSlot::Toenails},
};

constexpr Slot tops[] = {
    {"T-shirts", ClothesSlot::TShirts, Emptied::ByMen},
    {"Tank tops", ClothesSlot::TankTops, Emptied::ByMen},
    {"Crop tops", ClothesSlot::CropTops, Emptied::Never, MadeFor::Women},
    {"Corsets", ClothesSlot::Corsets, Emptied::Never, MadeFor::Women},
    {"Base layers", ClothesSlot::BaseTops},
    {"Shirts", ClothesSlot::Shirts, Emptied::ByMen},
    {"Sweatshirts", ClothesSlot::Sweatshirts, Emptied::ByMen},
    {"Hoodies", ClothesSlot::Hoodies, Emptied::ByMen},
    {"Jackets", ClothesSlot::Jackets},
    {"Gilets", ClothesSlot::Gilets, Emptied::Always, MadeFor::Men},
    {"Body armour", ClothesSlot::BodyArmour},
};

constexpr Slot bottoms[] = {
    {"Trousers", ClothesSlot::Trousers, Emptied::Never},
    {"Shorts", ClothesSlot::Shorts, Emptied::Never},
    {"Skirts", ClothesSlot::Skirts, Emptied::Never, MadeFor::Women},
    {"Leggings", ClothesSlot::BaseBottoms, Emptied::Never},
    {"Dresses", ClothesSlot::Dresses, Emptied::Never, MadeFor::Women},
    {"Overalls", ClothesSlot::Overalls, Emptied::Never},
    {"Swimsuits", ClothesSlot::Swimsuits, Emptied::Never, MadeFor::Women},
    {"Costumes", ClothesSlot::Costumes, Emptied::Never, MadeFor::Women},
};

constexpr Slot feet[] = {
    {"Shoes", ClothesSlot::Shoes},
    {"Boots", ClothesSlot::Boots},
    {"Socks", ClothesSlot::Socks},
};

constexpr Slot headwear[] = {
    {"Hats", ClothesSlot::Hats},
    {"Helmets", ClothesSlot::Helmets},
    {"Masks", ClothesSlot::Masks},
    {"Bandanas & balaclavas", ClothesSlot::FaceCloths},
    {"Headbands", ClothesSlot::Headbands},
    {"Headphones", ClothesSlot::Headphones},
    {"Goggles", ClothesSlot::Goggles, Emptied::Always, MadeFor::Men},
    {"Sunglasses", ClothesSlot::Sunglasses},
    {"Glasses", ClothesSlot::Glasses},
};

constexpr Slot accessories[] = {
    {"Watches", ClothesSlot::Watches},
    {"Bracelets", ClothesSlot::Bracelets},
    {"Left bracelets", ClothesSlot::LeftBracelets},
    {"Rings", ClothesSlot::Rings},
    {"Gloves", ClothesSlot::Gloves},
    {"Necklaces", ClothesSlot::Necklaces},
    {"Earrings", ClothesSlot::Earrings, Emptied::Always, MadeFor::Women},
    {"Piercings: earlobes", ClothesSlot::LobePiercings},
    {"Piercings: left ear", ClothesSlot::LeftEarPiercings},
    {"Piercings: right ear", ClothesSlot::RightEarPiercings},
    {"Piercings: nose", ClothesSlot::NosePiercings},
    {"Piercings: lip", ClothesSlot::LipPiercings},
    {"Piercings: left brow", ClothesSlot::LeftBrowPiercings},
    {"Piercings: right brow", ClothesSlot::RightBrowPiercings},
    {"Grillz", ClothesSlot::Grillz},
};

/* The ties for the bodies of men are in lent_ties.hpp. */
constexpr StoryPiece fromStory[] = {
    {"Red scarf", 0xebdc77de, MadeFor::Women, "From an outfit of the story"},
};

constexpr NumberedSlot beards[] = {
    {"Beard", ClothesSlot::Beard},          {"Moustache", ClothesSlot::Moustache},
    {"Chin beard", ClothesSlot::ChinBeard}, {"Chops", ClothesSlot::Chops},
    {"Stubble", ClothesSlot::Stubble},      {"Eyebrows", ClothesSlot::Brows, Emptied::Never},
};

constexpr NumberedSlot makeup[] = {
    {"Eyes", ClothesSlot::Eyes, Emptied::Never}, {"Lashes", ClothesSlot::Lashes, Emptied::Never},
    {"Full make-up", ClothesSlot::FullMakeup},   {"Blush", ClothesSlot::Blush},
    {"Eyeliner", ClothesSlot::Eyeliner},         {"Eyeshadow", ClothesSlot::Eyeshadow},
    {"Lipstick", ClothesSlot::Lipstick},         {"Eyebrow make-up", ClothesSlot::BrowMakeup},
};

struct Area {
    const char *label;
    TattooArea area;
};

constexpr Area areas[] = {
    {"Head", TattooArea::Head},          {"Neck", TattooArea::Neck},          {"Chest", TattooArea::Chest},
    {"Stomach", TattooArea::Stomach},    {"Back", TattooArea::Back},          {"Left arm", TattooArea::LeftArm},
    {"Right arm", TattooArea::RightArm}, {"Hands", TattooArea::Hands},        {"Left leg", TattooArea::LeftLeg},
    {"Right leg", TattooArea::RightLeg}, {"Other places", TattooArea::Other},
};
// NOLINTEND(modernize-use-designated-initializers)

struct Group {
    const char *label = "";
    uint32_t icon = icons::none;
    bool hasTies = false;
    List<const NumberedSlot> numbered;
    List<const Slot> slots;
    List<const StoryPiece> storyPieces;
};

constexpr Group groups[] = {
    {.label = "Hair & beard", .icon = icons::person, .numbered = beards, .slots = hair, .storyPieces = {}},
    {.label = "Make-up, eyes & nails", .icon = icons::brush, .numbered = makeup, .slots = face, .storyPieces = {}},
    {.label = "Tops", .icon = icons::hanger, .numbered = {}, .slots = tops, .storyPieces = {}},
    {.label = "Bottoms & dresses", .icon = icons::hanger, .numbered = {}, .slots = bottoms, .storyPieces = {}},
    {.label = "Shoes", .icon = icons::hanger, .numbered = {}, .slots = feet, .storyPieces = {}},
    {.label = "Hats, masks & glasses", .icon = icons::hanger, .numbered = {}, .slots = headwear, .storyPieces = {}},
    {
        .label = "Accessories",
        .icon = icons::hanger,
        .hasTies = true,
        .numbered = {},
        .slots = accessories,
        .storyPieces = fromStory,
    },
};

constexpr int32_t hairGroup = 0;
constexpr int32_t faceGroup = 1;

/* --- Slots with names ------------------------------------------------------------------------ */

constexpr int32_t slotCount = [] {
    int32_t all = 0;
    for (const Group &group : groups) {
        all += group.slots.size();
    }
    return all;
}();

constexpr Item noClothes[] = {Info("Nothing in the shops for this character", nullptr)};

Page groupPages[count(groups)];
Page slotPages[slotCount]; /* of all groups, one after the other */
Item groupItems[24];

const Slot &slotOf(const Page &page) {
    auto index = static_cast<int32_t>(&page - slotPages);
    const Group *group = groups;
    while (index >= group->slots.size()) {
        index -= group->slots.size();
        group++;
    }
    return group->slots[index];
}

void openSlot(const Page &page) {
    const Slot &slot = slotOf(page);
    const MadeFor wearer = fitting::madeFor();
    const bool canBeEmpty = who::isPlayer() && (slot.emptied == Emptied::Always ||
                                                (slot.emptied == Emptied::ByMen && wearer == MadeFor::Men));
    shelf.fill(clothesFor(slot.slot, wearer, shelf.room()));
    const List<const Item> rows = shelf.rows(canBeEmpty ? slot.slot : ClothesSlot::None);
    slotPages[&page - slotPages].items = rows.size() > 0 ? rows : List<const Item>(noClothes);
}

/* --- Slots with numbers ---------------------------------------------------------------------- */

/* A slider for all that goes in a slot, where 0 is nothing. */
class NumberedPieces {
  public:
    void show(const NumberedSlot &slot) {
        slot_ = &slot;
        ids_.clear();
        const uint32_t worn = fitting::pieceIn(slot.slot).id;
        const int32_t first = slot.emptied == Emptied::Never ? 1 : 0;
        chosen_ = first;
        for (const ClothesPiece &piece : clothesFor(slot.slot, MadeFor::Anyone, shelf.room())) {
            if (ids_.add(piece.id) && piece.id == worn) {
                chosen_ = ids_.size();
            }
        }
        range_ = {.min = first, .max = ids_.size(), .step = 1, .initial = first};
    }

    [[nodiscard]] Item item() {
        return Number(slot_->label, chosen_, range_).with(this).onChange(change).needs(needs<Clothes::needs>);
    }

  private:
    static constexpr int32_t most = 160;

    static void change(const Item &item) { item.context<NumberedPieces>().putOnChosen(); }

    void putOnChosen() const {
        if (chosen_ > 0) {
            fitting::putOn({.id = ids_[chosen_ - 1], .slot = slot_->slot});
        } else {
            fitting::takeOff({.slot = slot_->slot});
        }
    }

    const NumberedSlot *slot_ = nullptr;
    FixedList<uint32_t, most> ids_;
    IntRange range_ = {};
    int32_t chosen_ = 0;
};

NumberedPieces numbered[count(makeup)]; /* the longest table */

/* --- Pieces from the story ------------------------------------------------------------------- */

/* Puts a single piece on and takes it off. */
class StoryPieceSwitch {
  public:
    /* Returns false when the game does not have it, or not for this wearer. */
    bool show(const StoryPiece &story, MadeFor wearer) {
        story_ = &story;
        piece_ = pieceOf(story.id);
        isOn_ = piece_ && dresser.pieceIn(piece_.slot) == piece_;
        /* The outfits of the story have nothing from the shops that tells who they are for. */
        return piece_ && (story.madeFor == wearer || isOn_);
    }

    [[nodiscard]] Item item() {
        return Toggle(story_->label, isOn_)
            .with(this)
            .onChange(change)
            .needs(needs<Clothes::needs>)
            .about(story_->about);
    }

  private:
    static void change(const Item &item) { item.context<StoryPieceSwitch>().apply(); }

    void apply() const {
        if (isOn_) {
            dresser.putOn(piece_);
        } else {
            dresser.takeOff(piece_.slot);
        }
    }

    const StoryPiece *story_ = nullptr;
    ClothesPiece piece_;
    bool isOn_ = false;
};

StoryPieceSwitch storySwitches[count(fromStory)];

/* --- Ties ------------------------------------------------------------------------------------ */

/* A choice between the ties of men. "Disable all mods" and its undo only change the number. */
class TieChoice {
  public:
    [[nodiscard]] int32_t &number() { return number_; }

    /* Returns false when no tie fits this wearer. */
    bool show(MadeFor wearer) {
        if (number_ == known_ && !dresser.isBusy()) {
            readWorn();
        }
        return wearer == MadeFor::Men || number_ > 0;
    }

    [[nodiscard]] Item item() {
        return Choice("Tie", number_, LentTies::names())
            .withoutPosition()
            .needs(needs<Clothes::needs, outfitNeeds>)
            .about("Goes with a shirt. It takes a moment to load");
    }

    void frame() {
        constexpr uint32_t framesBetween = 15;
        if (number_ != known_) {
            known_ = number_;
            putOnChosen();
        } else if ((number_ > 0 || lentTies.isAnyLent()) && !dresser.isBusy() && frameNumber() % framesBetween == 0) {
            lentTies.returnUnused();
            readWorn();
        }
    }

    void forget() {
        number_ = 0;
        known_ = 0;
    }

  private:
    void readWorn() {
        number_ = LentTies::numberOf(dresser.pieceIn(ClothesSlot::Neckwear));
        known_ = number_;
    }

    void putOnChosen() const {
        if (number_ > 0) {
            dresser.putOn(LentTies::at(number_));
        } else {
            dresser.takeOff(ClothesSlot::Neckwear);
        }
    }

    int32_t number_ = 0;
    int32_t known_ = 0; /* the number that the player wears, or will soon */
};

TieChoice tieChoice;

void openGroup(const Page &page) {
    const auto index = static_cast<int32_t>(&page - groupPages);
    const Group &group = groups[index];
    const MadeFor wearer = fitting::madeFor();
    int32_t used = 0;
    int32_t slotIndex = 0;
    for (int32_t i = 0; i < index; i++) {
        slotIndex += groups[i].slots.size();
    }
    for (const Slot &slot : group.slots) {
        Page &slotPage = slotPages[slotIndex++];
        slotPage = {.title = slot.label, .items = noClothes, .opened = openSlot, .picture = Shelf::pictureOf};
        if (slot.madeFor == MadeFor::Anyone || slot.madeFor == wearer) {
            groupItems[used++] = Submenu(slot.label, slotPage);
        }
    }
    for (int32_t i = 0; i < group.numbered.size(); i++) {
        numbered[i].show(group.numbered[i]);
        groupItems[used++] = numbered[i].item();
    }
    for (const StoryPiece &story : group.storyPieces) {
        StoryPieceSwitch &control = storySwitches[&story - fromStory];
        if (who::isPlayer() && control.show(story, wearer)) {
            groupItems[used++] = control.item();
        }
    }
    if (who::isPlayer() && group.hasTies && tieChoice.show(wearer)) {
        groupItems[used++] = tieChoice.item();
    }
    groupPages[index].items = {groupItems, used};
}

/* --- Tattoos --------------------------------------------------------------------------------- */

Page areaPages[count(areas)];
Item tattooKinds[count(areas) + 1];

void openArea(const Page &page) {
    const auto index = static_cast<int32_t>(&page - areaPages);
    shelf.fill(tattoosFor(areas[index].area, shelf.room()));
    areaPages[index].items = shelf.rows(ClothesSlot::None);
}

void removeTattoos() {
    static ClothesPiece room[mostClothesOnPerson];
    const auto visitTattoos = [](const Clothes &clothes, auto visit) {
        for (const ClothesPiece &piece : clothes.pieces(room)) {
            if (tattooAreaOf(piece) != TattooArea::None) {
                visit(piece);
            }
        }
    };
    if (who::isPlayer()) {
        visitTattoos(Dresser::clothes(), [](const ClothesPiece &piece) { dresser.takeOff(piece.slot); });
        return;
    }
    for (const Person &person : who::others()) {
        visitTattoos(person.clothes(), [&](const ClothesPiece &piece) { othersDresser.clear(person, piece); });
    }
}

Page tattoosPage = {
    .title = "Tattoos",
    .items = noClothes,
    .opened =
        [](const Page & /*page*/) {
            int32_t used = 0;
            for (int32_t i = 0; i < count(areas); i++) {
                areaPages[i] = {
                    .title = areas[i].label,
                    .items = noClothes,
                    .opened = openArea,
                    .picture = Shelf::pictureOf,
                };
                tattooKinds[used++] = Submenu(areas[i].label, areaPages[i]);
            }
            tattooKinds[used++] = Action("Remove all tattoos", removeTattoos).needs(needs<Clothes::needs>);
            tattoosPage.items = {tattooKinds, used};
        },
};

/* --- What the player wears ------------------------------------------------------------------- */

/* The slot, when the wardrobe has it. */
const Slot *findSlot(ClothesSlot wanted) {
    for (const Group &group : groups) {
        for (const Slot &slot : group.slots) {
            if (slot.slot == wanted) {
                return &slot;
            }
        }
    }
    return nullptr;
}

/* Not for hair, make-up and the like. */
bool isGarment(ClothesSlot wanted) {
    const Slot *const slot = findSlot(wanted);
    const auto isIn = [slot](const Group &group) { return slot >= group.slots.begin() && slot < group.slots.end(); };
    return slot && !isIn(groups[hairGroup]) && !isIn(groups[faceGroup]);
}

bool hasNumbers(ClothesSlot wanted) {
    for (const Group &group : groups) {
        for (const NumberedSlot &slot : group.numbered) {
            if (slot.slot == wanted) {
                return true;
            }
        }
    }
    return false;
}

bool isFromStory(const ClothesPiece &piece) {
    for (const Group &group : groups) {
        for (const StoryPiece &story : group.storyPieces) {
            if (story.id == piece.id) {
                return true;
            }
        }
    }
    return false;
}

bool isInWardrobe(const ClothesPiece &piece) {
    return findSlot(piece.slot) || hasNumbers(piece.slot) || isFromStory(piece) || LentTies::numberOf(piece) > 0 ||
           tattooAreaOf(piece) != TattooArea::None;
}

/* Everything worn that the wardrobe can change. The shelf has other pieces, for the page in view. */
template <typename Test> List<ClothesPiece> wornPieces(Test test) {
    static ClothesPiece room[mostClothesOnPerson];
    int32_t used = 0;
    for (const ClothesPiece &piece : Dresser::clothes().pieces(room)) {
        if (test(piece)) {
            room[used++] = piece;
        }
    }
    return {room, used};
}

Page wornPage = {
    .title = "Take off",
    .items = noClothes,
    .opened =
        [](const Page & /*page*/) {
            const bool isMan = Dresser::clothes().madeFor() == MadeFor::Men;
            shelf.fill(wornPieces([isMan](const ClothesPiece &piece) {
                const Slot *slot = findSlot(piece.slot);
                return slot ? slot->emptied == Emptied::Always || (slot->emptied == Emptied::ByMen && isMan)
                            : tattooAreaOf(piece) != TattooArea::None;
            }));
            wornPage.items = shelf.rowsToTakeOff();
        },
    .picture = Shelf::pictureOf,
};

/* --- Random outfit --------------------------------------------------------------------------- */

constexpr ClothesSlot randomTops[] = {
    ClothesSlot::TShirts, ClothesSlot::TankTops, ClothesSlot::Shirts, ClothesSlot::Sweatshirts, ClothesSlot::Hoodies,
};
constexpr ClothesSlot randomBottoms[] = {
    ClothesSlot::Trousers,
    ClothesSlot::Trousers,
    ClothesSlot::Shorts,
};
constexpr ClothesSlot randomShoes[] = {
    ClothesSlot::Shoes,
    ClothesSlot::Shoes,
    ClothesSlot::Boots,
};
constexpr ClothesSlot randomExtras[] = {
    ClothesSlot::Hats, ClothesSlot::Sunglasses, ClothesSlot::Watches, ClothesSlot::Necklaces, ClothesSlot::Jackets,
};

/* Something from one of the slots, or an empty one. */
ClothesPiece randomPiece(List<const ClothesSlot> slots, MadeFor wearer) {
    static ClothesPiece room[mostClothesInSlot]; /* not the shelf, as this also happens while a page is open */
    const List<ClothesPiece> pieces = clothesFor(slots[randomBelow(slots.size())], wearer, room);
    return pieces.size() > 0 ? pieces[randomBelow(pieces.size())] : ClothesPiece();
}

/* Also takes off what is in the other slots. Without anything to put on, the old clothes stay. */
void putOnRandom(List<const ClothesSlot> slots) {
    const ClothesPiece piece = randomPiece(slots, Dresser::clothes().madeFor());
    if (!piece) {
        return;
    }
    for (const ClothesSlot other : slots) {
        dresser.takeOff(other);
    }
    dresser.putOn(piece);
}

void wearRandomOutfit() {
    putOnRandom(randomTops);
    putOnRandom(randomBottoms);
    putOnRandom(randomShoes);
    for (const ClothesSlot &slot : randomExtras) {
        if (randomBelow(2) == 0) {
            putOnRandom({&slot, 1});
        } else {
            dresser.takeOff(slot);
        }
    }
}

/* Random outfits for others, who only get something in the place of what they wear. Going through the shops takes long,
 * so there is one person in each frame. */
class RandomOthers {
  public:
    void start() { waiting_ = who::others(); }

    void frame() {
        if (waiting_.isEmpty()) {
            return;
        }
        const Person person = waiting_[0];
        waiting_.remove(0);
        if (!person) {
            return;
        }
        const MadeFor wearer = fitOf(person);
        const auto putOnOne = [&](List<const ClothesSlot> slots) {
            if (const ClothesPiece piece = randomPiece(slots, wearer)) {
                othersDresser.putOn(person, piece);
            }
        };
        putOnOne(randomTops);
        putOnOne(randomBottoms);
        putOnOne(randomShoes);
        for (const ClothesSlot &slot : randomExtras) {
            if (randomBelow(2) == 0) {
                putOnOne({&slot, 1});
            }
        }
        showWorking();
    }

    void forget() { waiting_.clear(); }

  private:
    who::People waiting_;
};

RandomOthers randomOthers;

/* --- Only for others ------------------------------------------------------------------------- */

/* So that nobody is left without clothes by looking like the player. */
bool isPlayerBare() {
    static ClothesPiece room[mostClothesOnPerson];
    const Clothes clothes = Dresser::clothes();
    return clothes.garments(room).size() == 0 || (isPlayerCharacter() && !clothes.isDressed());
}

void makeOthersLookLikeMe() {
    if (isPlayerBare()) {
        showProblem("Put some clothes on first.");
        return;
    }
    for (const Person &person : who::others()) {
        othersDresser.rememberOwn(person);
        dressLikePlayer(person);
    }
}

void giveBackOwnClothes() {
    bool isAnyChanged = false;
    for (const Person &person : who::others()) {
        isAnyChanged |= othersDresser.giveBackOwn(person);
    }
    if (!isAnyChanged) {
        showProblem("There is nothing to give back.");
    }
}

/* --- Saved outfits --------------------------------------------------------------------------- */

/* An outfit as numbers for the settings: who it is for, and then the pieces. */
class SavedOutfit {
  public:
    constexpr List<uint32_t> numbers() { return numbers_; }

    [[nodiscard]] MadeFor madeFor() const { return static_cast<MadeFor>(numbers_[0]); }
    [[nodiscard]] bool isEmpty() const { return numbers_[1] == 0; }

    [[nodiscard]] int32_t size() const {
        int32_t used = 0;
        while (used < mostPieces && numbers_[used + 1] != 0) {
            used++;
        }
        return used;
    }

    void clear() {
        for (uint32_t &number : numbers_) {
            number = 0;
        }
    }

    void save() {
        clear();
        numbers_[0] = static_cast<uint32_t>(Dresser::clothes().madeFor());
        int32_t used = 0;
        for (const ClothesPiece &piece : wornPieces(isInWardrobe)) {
            if (used < mostPieces) {
                numbers_[++used] = piece.id;
            }
        }
    }

    void load() const {
        for (const ClothesPiece &piece : wornPieces(isInWardrobe)) {
            dresser.takeOff(piece.slot);
        }
        for (int32_t i = 0; i < size(); i++) {
            const ClothesPiece saved = {.id = numbers_[i + 1]};
            const int32_t tie = LentTies::numberOf(saved);
            if (const ClothesPiece piece = tie > 0 ? LentTies::at(tie) : pieceOf(saved.id)) {
                dresser.putOn(piece);
            }
        }
    }

    /* Those that the game knows by itself, so no lent ties. */
    template <typename Visit> void visitPieces(Visit visit) const {
        for (int32_t i = 0; i < size(); i++) {
            const ClothesPiece piece = pieceOf(numbers_[i + 1]);
            if (piece && LentTies::numberOf(piece) == 0) {
                visit(piece);
            }
        }
    }

  private:
    static constexpr int32_t mostPieces = 63;

    uint32_t numbers_[mostPieces + 1] = {};
};

constexpr IntRange outfitRange = {.min = 1, .max = 20, .step = 1, .initial = 1};

int32_t outfitNumber;
SavedOutfit outfits[outfitRange.max];
SlotName outfitNames[count(outfits)];

SavedOutfit &chosenOutfit() {
    return outfits[outfitNumber - 1];
}

void writeSlot(TextWriter &out, int32_t index) {
    const SavedOutfit &outfit = outfits[index];
    if (outfit.isEmpty()) {
        out.append("Empty");
    } else if (const char *name = outfitNames[index]; *name != '\0') {
        out.append(name);
    } else {
        out.append(outfit.madeFor() == MadeFor::Women ? "For women, " : "For men, ", outfit.size(), " pieces");
    }
}

void writeOutfit(TextWriter &out) {
    writeSlot(out, outfitNumber - 1);
}

SavedOutfit remembered;

SlotChanges changes;

void saveOutfit() {
    if (changes.canSave(chosenOutfit().isEmpty(), outfitNumber)) {
        chosenOutfit().save();
        showHelp("Outfit saved.");
    }
}

void clearOutfit() {
    if (changes.canClear(chosenOutfit().isEmpty(), outfitNumber)) {
        chosenOutfit().clear();
        outfitNames[outfitNumber - 1][0] = '\0';
        showHelp("The slot is empty now.");
    }
}

void wearOutfit(const SavedOutfit &outfit) {
    if (outfit.isEmpty()) {
        showProblem("This slot is empty.");
    } else if (outfit.madeFor() != Dresser::clothes().madeFor()) {
        showProblem("This outfit does not fit this character.");
    } else {
        outfit.load();
    }
}

/* Only the garments and accessories, in the place of what they wear: the rest is about the player's own body. */
void dressOthersIn(const SavedOutfit &outfit) {
    if (outfit.isEmpty()) {
        showProblem("This slot is empty.");
        return;
    }
    bool isAnyDressed = false;
    for (const Person &person : who::others()) {
        if (fitOf(person) != outfit.madeFor()) {
            continue;
        }
        outfit.visitPieces([&](const ClothesPiece &piece) {
            if (isGarment(piece.slot)) {
                isAnyDressed |= othersDresser.putOn(person, piece);
            }
        });
    }
    if (!isAnyDressed) {
        showProblem("This outfit does not fit anybody you chose.");
    }
}

/* A row for each slot, with an ID that stays whatever is in it. */
constexpr SlotKeys<count(outfits)> slotIds("slot_", 1);
char slotLabels[count(outfits)][sizeof(SlotName)];

struct OutfitRows {
    Item items[count(outfits)];

    constexpr OutfitRows() {
        for (int32_t i = 0; i < count(outfits); i++) {
            items[i] = Action(slotLabels[i],
                              [](const Item &item) {
                                  const auto &outfit = item.context<SavedOutfit>();
                                  who::isPlayer() ? wearOutfit(outfit) : dressOthersIn(outfit);
                              })
                           .with(&outfits[i])
                           .id(slotIds.text[i])
                           .needs(needs<Clothes::needs>);
        }
    }
};
constexpr OutfitRows outfitRows;

constexpr Page allOutfitsPage = {
    .title = "All saved outfits",
    .items = outfitRows.items,
    .opened =
        [](const Page & /*page*/) {
            for (int32_t i = 0; i < count(outfits); i++) {
                char label[sizeof slotLabels[i]];
                TextWriter out(label);
                writeSlot(out, i);
                setSlotLabel(slotLabels[i], label);
            }
        },
    .hasFixedRows = true,
};

void writeChosenRow(TextWriter &out) {
    out.append("all_saved_outfits/", slotIds.text[outfitNumber - 1]);
}

/* --- A new outfit every few seconds ---------------------------------------------------------- */

constexpr const char *surpriseNames[] = {"Off", "5 seconds", "10 seconds", "30 seconds", "60 seconds", nullptr};
constexpr float surpriseSeconds[] = {0.0F, 5.0F, 10.0F, 30.0F, 60.0F};
static_assert(count(surpriseNames) == count(surpriseSeconds) + 1, "one name for each time");

/* Dresses one character, who gets their own clothes back in the end. The other one is left alone. */
class Surprises {
  public:
    [[nodiscard]] constexpr int32_t &chosen() { return chosen_; }

    void forget() {
        chosen_ = 0;
        model_ = 0;
    }

    void frame() {
        if (chosen_ == 0 && model_ == 0) {
            return;
        }
        const Player player = Player::current();
        const uint64_t model = player.isAlive() ? player.model() : 0;
        if (model == 0 || (model_ != 0 && model != model_) || Clothes::isChanging() || dresser.isWaiting()) {
            return;
        }
        if (chosen_ == 0) {
            before_.load();
            model_ = 0;
            return;
        }
        waited_ += frameSeconds();
        if (model_ == 0) {
            before_.save();
            model_ = model;
        } else if (waited_ < surpriseSeconds[chosen_]) {
            return;
        }
        waited_ = 0.0F;
        wearRandomOutfit();
    }

  private:
    int32_t chosen_ = 0;
    uint64_t model_ = 0; /* who wears them, or 0 */
    SavedOutfit before_;
    float waited_ = 0.0F;
};

Surprises surprises;

/* --- Keeping an outfit on -------------------------------------------------------------------- */

/* Puts the clothes back that the game changed, such as after a mission. */
class OutfitLock {
  public:
    [[nodiscard]] constexpr bool &isOn() { return isOn_; }

    /* Something else than the wardrobe may change the clothes, just this time. */
    void renew() { hasPieces_ = false; }

    void frame() {
        constexpr uint32_t framesBetween = 60;
        if (!isOn_) {
            hasPieces_ = false;
            return;
        }
        if (Clothes::isChanging() || dresser.isWaiting() || frameNumber() % framesBetween != 0) {
            return;
        }
        const Player player = Player::current();
        if (!hasPieces_ || changes_ != dresser.changes() || model_ != player.model()) {
            remember(player);
        } else {
            restore();
        }
    }

  private:
    void remember(const Player &player) {
        pieces_.clear();
        for (const ClothesPiece &piece : wornPieces(isInWardrobe)) {
            pieces_.add(piece);
        }
        hasPieces_ = true;
        changes_ = dresser.changes();
        model_ = player.model();
    }

    void restore() const {
        for (const ClothesPiece &piece : wornPieces(isInWardrobe)) {
            if (!pieces_.has(piece)) {
                dresser.takeOff(piece.slot);
            }
        }
        for (const ClothesPiece &piece : pieces_) {
            if (Dresser::clothes().pieceIn(piece.slot) != piece) {
                dresser.putOn(piece);
            }
        }
    }

    bool isOn_ = false;
    FixedList<ClothesPiece, mostClothesOnPerson> pieces_;
    bool hasPieces_ = false;
    uint32_t changes_ = 0;
    uint64_t model_ = 0;
};

OutfitLock lock;

/* --- Settings -------------------------------------------------------------------------------- */

constexpr SlotKeys<count(outfits)> keys("outfit");
constexpr SlotKeys<count(outfits)> nameKeys("outfit_name");

template <typename T, T... i> struct Settings {
    // NOLINTNEXTLINE(readability-identifier-naming): a constant, which the linter does not see in a template
    static constexpr Setting table[] = {
        {"outfit_slot", outfitNumber, outfitRange},
        {keys.text[i], outfits[i].numbers()}...,
        {nameKeys.text[i], outfitNames[i]}...,
    };
};

using AllSettings = __make_integer_seq<Settings, int32_t, count(outfits)>;

/* --- The page -------------------------------------------------------------------------------- */

constexpr const OffsetId *clothesNeeds = needs<Clothes::needs>;

template <int32_t index> constexpr Item groupItem() {
    return who::forEverybody(
        Submenu(groups[index].label, groupPages[index]).icon(groups[index].icon).needs(clothesNeeds));
}

constexpr Item randomOutfitItems[] = {
    who::forEverybody(Action("Random outfit", [] { who::isPlayer() ? wearRandomOutfit() : randomOthers.start(); })
                          .needs(clothesNeeds)),
    who::forEverybody(Action("Undo last change", fitting::undo)
                          .needs(clothesNeeds)
                          .about("Puts back on what was worn before the last change")),
};

constexpr Item othersOutfitItems[] = {
    who::forOthers(Action("Their own clothes", giveBackOwnClothes)
                       .needs(needs<Clothes::needs, outfitNeeds>)
                       .about("Gives back all that they wore before you changed anything")),
    who::forOthers(Action("Look like me", makeOthersLookLikeMe)
                       .needs(needs<Clothes::needs, Lookalike::needs>)
                       .about("Gives them your body and clothes")),
};

constexpr Item hairItems[] = {
    groupItem<hairGroup>(),
};

constexpr Item tattooItems[] = {
    who::forEverybody(Submenu("Tattoos", tattoosPage).icon(icons::named("blip_store_tattoo")).needs(clothesNeeds)),
};

constexpr Item outfitOptionItems[] = {
    who::forPlayer(Toggle("Lock outfit", lock.isOn())
                       .needs(clothesNeeds)
                       .about("Puts your clothes back on when the game changes them, such as after a mission")),
    who::forPlayer(Choice("Random outfit every", surprises.chosen(), surpriseNames)
                       .withoutPosition()
                       .needs(clothesNeeds)
                       .about("Changes your clothes again and again; Off gives back what you wore before")),
    who::forPlayer(wardrobeCamItem),
};

constexpr Item clothesItems[] = {
    who::forPlayer(Submenu("Take off", wornPage).needs(clothesNeeds).about("Shows what you wear; Cross takes it off")),
    groupItem<2>(),
    groupItem<3>(),
    groupItem<4>(),
    groupItem<5>(),
    groupItem<6>(),
};

constexpr Item faceItems[] = {
    groupItem<faceGroup>(),
    who::forPlayer(Submenu("Shape of the face", faceEditorPage).icon(icons::person)),
};

constexpr Item savedOutfitItems[] = {
    who::forPlayer(
        Number("Slot", outfitNumber, outfitRange).about("20 places for outfits, kept in the settings of the menu")),
    who::forPlayer(Info("In this slot", writeOutfit)),
    who::forPlayer(Action("Save current outfit here", saveOutfit)
                       .needs(clothesNeeds)
                       .about("Asks before it replaces another outfit")),
    who::forPlayer(Action("Wear saved outfit", [] { wearOutfit(chosenOutfit()); })
                       .needs(clothesNeeds)
                       .addedAs(writeChosenRow)
                       .about("An outfit for women only fits a woman, and one for men only a man")),
    who::forPlayer(Action("Name this slot", [] { typeSlotName(outfitNames[outfitNumber - 1]); })
                       .needs(needs<typingNeeds>)
                       .about("The slot shows this name as long as there is an outfit in it")),
    who::forPlayer(Action("Clear this slot", clearOutfit)),
    who::forEverybody(Submenu("All saved outfits", allOutfitsPage)
                          .needs(clothesNeeds)
                          .about("Triangle adds one of them to the wheel and the like, as on Wear saved outfit")),
};

void init() {
    surprises.forget();
    dresser.forget();
    othersDresser.forget();
    randomOthers.forget();
    lentTies.forget();
    tieChoice.forget();
    for (int32_t i = 0; i < count(groups); i++) {
        groupPages[i] = {.title = groups[i].label, .items = noClothes, .opened = openGroup};
    }
}

} // namespace

int32_t *lentTie() {
    return lentTies.isAnyLent() ? &tieChoice.number() : nullptr;
}

void allowNewOutfit() {
    dresser.forget();
    lock.renew();
}

void rememberClothes() {
    remembered.save();
}

void wearRememberedClothes() {
    if (!remembered.isEmpty() && remembered.madeFor() == Dresser::clothes().madeFor()) {
        remembered.load();
        lock.renew();
    }
}

const Feature wardrobeFeature = {
    .settings = AllSettings::table,
    .init = init,
    .frame =
        [] {
            surprises.frame();
            tieChoice.frame();
            dresser.frame();
            lock.frame();
            randomOthers.frame();
            othersDresser.frame();
        },
    .stop =
        [] {
            dresser.takeBackTies();
            randomOthers.forget();
            const bool isDoneWithOthers = othersDresser.stop();
            return isDoneWithOthers && !dresser.isWaiting() && !lentTies.isAnyLent();
        },
};

const Rows randomOutfitRows = randomOutfitItems;
const Rows othersOutfitRows = othersOutfitItems;
const Rows hairRows = hairItems;
const Rows tattooRows = tattooItems;
const Rows outfitOptionRows = outfitOptionItems;
const Rows clothesRows = clothesItems;
const Rows faceRows = faceItems;
const Rows savedOutfitRows = savedOutfitItems;
