#include "self/borrowed_look.hpp"

#include "common/fixed_list.hpp"
#include "common/people.hpp"
#include "common/saved_model.hpp"
#include "self/body_sliders.hpp"
#include "self/borrowed_clothes.hpp"
#include "self/dresser.hpp"
#include "self/model.hpp"

using namespace ol;

namespace {

/* Whose look Jason and Lucia have, or 0 for their own. */
uint32_t models[characterCount * 2];

bool wearsClothes; /* of the same person */
bool walksLikeThem;
BorrowedClothes clothes[characterCount];

uint64_t lookOf(int32_t character) {
    return character == noCharacter ? 0 : modelAt(models, character);
}

/* Why the player cannot have another look now, or nullptr. */
const char *whyNot() {
    return hasOtherModel() ? "You are somebody else now. Choose \"Back to my character\" first." : nullptr;
}

/* --- The pieces of a look -------------------------------------------------------------------- */

constexpr ClothesSlot head{0x378ad10c};
constexpr ClothesSlot upperBody{0x3817131d};
constexpr ClothesSlot lowerBody{0x44925bfd};
constexpr ClothesSlot hands{0x9d283797};
constexpr ClothesSlot build{0x1e047664}; /* only changes the shape of the others, and shows nothing itself */

constexpr ClothesSlot facialHair[] = {
    ClothesSlot::Beard, ClothesSlot::Moustache, ClothesSlot::ChinBeard, ClothesSlot::Chops, ClothesSlot::Stubble,
};

/* What makes the looks of somebody. The two characters have pieces of their own for most of it. */
constexpr ClothesSlot lookSlots[] = {
    head,
    upperBody,
    lowerBody,
    hands,
    build,
    ClothesSlot{0x8c8f5410}, /* hair on the body */
    ClothesSlot::Eyes,
    ClothesSlot::Brows,
    ClothesSlot::Lashes,
    ClothesSlot::ChestHair,
    ClothesSlot::Beard,
    ClothesSlot::Moustache,
    ClothesSlot::ChinBeard,
    ClothesSlot::Chops,
    ClothesSlot::Stubble,
    ClothesSlot::Hair,
};

bool isOfLook(const ClothesPiece &piece) {
    if (tattooAreaOf(piece) != TattooArea::None) {
        return true;
    }
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesSlot slot : lookSlots) {
        if (piece.slot == slot) {
            return true;
        }
    }
    return false;
}

constexpr int32_t mostLookPieces = mostClothesOnPerson / 2;
using LookPieces = FixedList<ClothesPiece, mostLookPieces>;

LookPieces lookPiecesOf(List<const ClothesPiece> pieces) {
    LookPieces found;
    for (const ClothesPiece &piece : pieces) {
        if (isOfLook(piece)) {
            found.add(piece);
        }
    }
    return found;
}

LookPieces wornLookPieces() {
    static ClothesPiece room[mostClothesOnPerson];
    return lookPiecesOf(Player::current().clothes().pieces(room));
}

ClothesPiece pieceIn(List<const ClothesPiece> pieces, ClothesSlot slot) {
    for (const ClothesPiece &piece : pieces) {
        if (piece.slot == slot) {
            return piece;
        }
    }
    return {};
}

/* What nobody may be without, whatever the other person lacks. */
bool isPartOfBody(const ClothesPiece &piece) {
    return piece.slot == head || piece.slot == upperBody || piece.slot == lowerBody || piece.slot == ClothesSlot::Eyes;
}

/* The pieces of somebody, and what they say together that no single piece of the player can. */
class LookSource {
  public:
    explicit LookSource(const Outfit &outfit) : all_(piecesOf(outfit, room_)) {}

    /* Some have a simple figure in one piece instead, which does not fit anybody else. */
    [[nodiscard]] bool hasBody() const { return pieceIn(all_, upperBody) || pieceIn(all_, lowerBody); }

    struct Outcome {
        int32_t done = 0;                               /* pieces of the player that look like theirs now */
        Disguise::Result room = Disguise::Result::Done; /* or why some of them have to wait */
    };

    Outcome putOn(const LookPieces &worn) {
        const ClothesPiece beard = facialHairWithout(worn);
        const Disguise::Trait tone =
            traitFrom(skinTone, {tone_, 1}, [](const ClothesPiece & /*piece*/) { return true; });
        Outcome outcome;
        for (int32_t i = 0; i < worn.size(); i++) {
            const bool isLast = i == worn.size() - 1;
            FixedList<Disguise::Trait, 1 + count(added_) + 1> traits;
            traits.add(tone);
            if (isLast) {
                addSharedTo(traits, worn, worn[i]);
            }
            const Disguise::Result result = Disguise::put(worn[i], sameAs(worn[i]), {traits.begin(), traits.size()},
                                                          worn[i].slot == build ? beard : ClothesPiece{});
            if (result == Disguise::Result::Done) {
                outcome.done++;
            } else if (result != Disguise::Result::NotPossible) {
                outcome.room = result;
            }
        }
        return outcome;
    }

  private:
    static constexpr uint32_t skinTone = 0x0d6de047;
    static constexpr uint32_t hairColours =
        0xb28c2b3f; /* pairs of a kind of hair and its colour, the last one counts */

    /* Changes to the shape of the body and the face, which the game adds up over all pieces. */
    static constexpr uint32_t shapes[] = {0x36313cc7, 0x02484ea6, 0x6b3fb5a6, 0x179c8d5c, 0x63d3733d};
    static constexpr int32_t mostValues = 32; /* of one kind, as many as the game takes from a piece */

    /* Their facial hair when the player is clean-shaven. */
    [[nodiscard]] ClothesPiece facialHairWithout(const LookPieces &worn) const {
        for (const ClothesSlot slot : facialHair) {
            const ClothesPiece theirs = pieceIn(all_, slot);
            if (theirs && !pieceIn({worn.begin(), worn.size()}, slot)) {
                return theirs;
            }
        }
        return {};
    }

    /* Almost everybody has the plain hands that come with the body. */
    [[nodiscard]] ClothesPiece sameAs(const ClothesPiece &piece) const {
        const ClothesPiece theirs = pieceIn(all_, piece.slot);
        if (theirs) {
            return theirs;
        }
        if (piece.slot == hands) {
            return rootOf(piece);
        }
        return isPartOfBody(piece) ? piece : ClothesPiece{};
    }

    template <typename Test>
    [[nodiscard]] Disguise::Trait traitFrom(uint32_t key, List<uint32_t> room, const Test &isWanted) const {
        int32_t used = 0;
        for (const ClothesPiece &piece : all_) {
            if (isWanted(piece)) {
                used += traitOf(piece, key, {room.begin() + used, room.size() - used}).size();
            }
        }
        return {.key = key, .values = {room.begin(), used}};
    }

    /* The game goes through the pieces in order, so the last one has the last word. */
    template <typename Traits> void addSharedTo(Traits &traits, const LookPieces &worn, const ClothesPiece &last) {
        const auto isSaidAlready = [&](const ClothesPiece &piece) {
            return piece.slot != last.slot && pieceIn({worn.begin(), worn.size()}, piece.slot);
        };
        traits.add(traitFrom(hairColours, colours_, [](const ClothesPiece & /*piece*/) { return true; }));
        for (int32_t i = 0; i < count(shapes); i++) {
            traits.add(traitFrom(List<const uint32_t>(shapes)[i], added_[i],
                                 [&](const ClothesPiece &piece) { return !isSaidAlready(piece); }));
        }
    }

    static inline ClothesPiece room_[mostClothesOnPerson];
    static inline uint32_t tone_[1];
    static inline uint32_t colours_[mostValues];
    static inline uint32_t added_[count(shapes)][mostValues];

    List<const ClothesPiece> all_;
};

/* As a part of the usual height, or 0 when it is not known. */
float heightOf(uint64_t model, const Outfit &outfit) {
    using Height = float(uint64_t model, const Outfit *outfit, uint32_t seed, bool orUsual);
    auto *const find = menu::addresses::personHeight.function<Height>();
    return find ? find(model, &outfit, 0, true) : 0.0F;
}

/* --- Keeping it on --------------------------------------------------------------------------- */

/* Puts the chosen look on the pieces that the player wears, also after a visit to the barber, a saved game or a change
 * to the other character. */
class LookKeeper {
  public:
    /* The player chose, and wants to hear how it went. */
    void change() {
        isAsked_ = true;
        waitingFor_ = 0;
        tried_ = {};
        checkSoon();
    }

    void checkSoon() { checkAt_ = frameNumber(); }

    /* A saved game has its own clothes. */
    void forgetClothes() {
        for (uint64_t &model : dressedAs_) {
            model = 0;
        }
    }

    void update() {
        if (isStopping_) {
            return;
        }
        const Player player = Player::current();
        const int32_t character = hasOtherModel() ? noCharacter : playerCharacter();
        if (character == noCharacter || !player.isAlive() || !isInControl()) {
            return;
        }
        if (isLeftBehind_) {
            isLeftBehind_ = false;
            isDressing_ = countOn(wornLookPieces()) > 0;
            Disguise::removeAll();
        }
        if (isDressing_) {
            finishDressing();
        } else if (loading_) {
            putOnLoaded(character);
        } else if (frameNumber() >= checkAt_) {
            checkAt_ = frameNumber() + framesBetween;
            check(character);
        }
    }

    void reset() { *this = {}; }

    /* Of the one whose look the character has on, or 0. */
    [[nodiscard]] float heightOn(int32_t character) const {
        return character == noCharacter ? 0.0F : List<const Shown>(shown_)[character].height;
    }

    /* Returns false until the player has their own look back. */
    bool stop() {
        if (Clothes::isChanging()) {
            return false;
        }
        if (isStopping_) {
            return true;
        }
        isStopping_ = true;
        release(loading_);
        release(source_);
        for (Shown &shown : shown_) {
            shown = {};
        }
        const bool isShown = !hasOtherModel() && countOn(wornLookPieces()) > 0;
        Disguise::removeAll();
        return !isShown || !renew();
    }

  private:
    static constexpr uint32_t framesBetween = 60;
    static constexpr uint32_t mostLoadFrames = 300;

    /* What the last try was for, so that one that does not work is not repeated. */
    struct Try {
        uint64_t model = 0;
        uint32_t pieces = 0;
        int32_t done = 0;

        friend bool operator==(const Try &a, const Try &b) = default;
    };

    struct Shown {
        uint64_t model = 0;
        float height = 0.0F;
    };

    Shown &shownBy(int32_t character) { return List<Shown>(shown_)[character]; }

    static bool isInControl() {
        return !menu::natives::playerHasControl.isKnown() || menu::natives::playerHasControl.call<bool>(0);
    }

    static int32_t countOn(const LookPieces &pieces) {
        int32_t on = 0;
        for (const ClothesPiece &piece : pieces) {
            on += Disguise::isOn(piece.id) ? 1 : 0;
        }
        return on;
    }

    using Disguises = FixedList<uint32_t, mostLookPieces>;

    static Disguises disguisesOf(const LookPieces &pieces) {
        Disguises disguises;
        for (const ClothesPiece &piece : pieces) {
            disguises.add(Disguise::of(piece.id));
        }
        return disguises;
    }

    static void removeFrom(const LookPieces &pieces) {
        for (const ClothesPiece &piece : pieces) {
            Disguise::remove(piece.id);
        }
    }

    static uint32_t sumOf(const LookPieces &pieces) {
        uint32_t sum = 0;
        for (const ClothesPiece &piece : pieces) {
            sum += piece.id;
        }
        return sum;
    }

    static Try tryFor(uint64_t model) {
        const LookPieces worn = wornLookPieces();
        return {.model = model, .pieces = sumOf(worn), .done = countOn(worn)};
    }

    static void release(Outfit &outfit) {
        if (outfit && outfit.isLoaded()) {
            outfit.release();
        }
        outfit = {};
    }

    void check(int32_t character) {
        const LookPieces worn = wornLookPieces();
        const uint64_t model = lookOf(character);
        if (worn.isEmpty() || Clothes::isChanging()) {
            return;
        }
        if (source_ && !source_.isLoaded()) { /* such as after a saved game */
            source_ = {};
            tried_ = {};
        }
        if (model == 0) {
            shownBy(character) = {};
            takeOff(worn);
        } else if (tryFor(model) != tried_) {
            startLoading(model);
            return;
        }
        if (changeClothes(character) && !isDressing_) {
            dress();
        }
    }

    /* Returns whether they change now. What the player changes later stays. */
    bool changeClothes(int32_t character) {
        const uint64_t model = wearsClothes ? shownBy(character).model : 0;
        uint64_t &dressedAs = List<uint64_t>(dressedAs_)[character];
        BorrowedClothes &theirs = List<BorrowedClothes>(clothes)[character];
        const bool isRight = model == dressedAs && (model != 0 || !theirs.areOn());
        if (isRight || dresser.isBusy()) {
            return false;
        }
        if (model == 0) {
            theirs.giveBack();
        } else if (dressedAs == 0 && theirs.areOn()) {
            theirs.putOnAgain(source_);
        } else {
            theirs.putOn(source_);
        }
        dressedAs = model;
        return true;
    }

    void takeOff(const LookPieces &worn) {
        const bool isShown = countOn(worn) > 0;
        removeFrom(worn);
        release(source_);
        tried_ = {};
        if (isShown) {
            dress();
        } else if (isAsked_) {
            isAsked_ = false;
            showHelp("You have your own look.");
        }
    }

    void startLoading(uint64_t model) {
        loading_ = Outfit::startLoading(model, 0);
        loadedFor_ = model;
        loadStart_ = frameNumber();
        if (!loading_) {
            tried_ = tryFor(model);
            tell("The game does not have this one.");
        }
    }

    void putOnLoaded(int32_t character) {
        if (!loading_.isLoaded()) {
            if (frameNumber() - loadStart_ > mostLoadFrames) {
                loading_.release();
                loading_ = {};
                tried_ = tryFor(loadedFor_);
                tell("It did not load. Try again.");
            }
            return;
        }
        if (loadedFor_ != lookOf(character)) { /* the player chose again, or is the other character now */
            release(loading_);
            return;
        }
        LookSource source(loading_);
        if (!source.hasBody()) {
            refuse(character, "This one is made too simply to copy. Choose somebody else.");
            return;
        }
        const LookPieces worn = wornLookPieces();
        const Disguises before = disguisesOf(worn);
        removeFrom(worn); /* they may have some of the same pieces */
        const auto [done, room] = source.putOn(worn);
        if (room != Disguise::Result::Done) {
            for (int32_t i = 0; i < worn.size(); i++) {
                Disguise::putBack(worn[i].id, before[i]);
            }
            if (room == Disguise::Result::NoRoomYet) {
                waitForRoom();
            } else {
                refuse(character, "You cannot have more new looks until you restart the game.");
            }
            return;
        }
        waitingFor_ = 0;
        tried_ = tryFor(loadedFor_);
        release(source_);
        source_ = loading_;
        loading_ = {};
        logLine(done, " of ", worn.size(), " pieces");
        if (done == 0) {
            shownBy(character) = {};
            tell("The game or another mod does not let your looks change now.");
            return;
        }
        shownBy(character) = {.model = loadedFor_, .height = heightOf(loadedFor_, source_)};
        changeClothes(character);
        dress();
    }

    /* The next check tries it again. */
    void waitForRoom() {
        release(loading_);
        tried_ = {};
        checkAt_ = frameNumber() + framesBetween;
        if (waitingFor_ == loadedFor_) {
            return;
        }
        waitingFor_ = loadedFor_;
        logLine("no room yet");
        if (isAsked_) {
            showHelp("Your new look comes in a moment.");
        }
    }

    /* The character keeps the look from before. */
    void refuse(int32_t character, const char *reason) {
        release(loading_);
        const uint64_t before = shownBy(character).model;
        putModel(models, character, before);
        tried_ = source_ ? tryFor(before) : Try{};
        logLine("refused");
        tell(reason);
    }

    void dress() {
        isDressing_ = true;
        isRenewing_ = false;
        dressedAt_ = frameNumber();
    }

    /* The body of the look before must not show through. */
    static bool renew() {
        const bool isRenewing = Player::current().clothes().renew();
        if (isRenewing) {
            clearBodyShape();
        }
        return isRenewing;
    }

    /* Another change of clothes may still be on its way. The look comes after it, as the game may still have the same
     * clothes with an earlier look. */
    void finishDressing() {
        if (Clothes::isChanging() || dresser.isWaiting()) {
            return;
        }
        if (!isRenewing_) {
            isRenewing_ = renew();
            return;
        }
        isDressing_ = false;
        checkSoon();
        logLine(Clothes::isRenewed() ? "shown after " : "not shown after ",
                static_cast<int32_t>(frameNumber() - dressedAt_), " frames");
        if (!Clothes::isRenewed()) {
            tell("You will see it after you change your clothes.");
        } else if (isAsked_) {
            isAsked_ = false;
            showHelp(newLookText());
        }
    }

    static const char *newLookText() {
        if (lookOf(playerCharacter()) == 0) {
            return "You have your own look.";
        }
        return wearsClothes ? "You look like them now, and wear their clothes." : "Only your look is different now.";
    }

    template <typename... Parts> static void logLine(const Parts &...parts) {
        char line[64];
        TextWriter(line).append("[look] ", parts...);
        log(line);
    }

    /* Only once for each choice. */
    void tell(const char *problem) {
        if (isAsked_) {
            showProblem(problem);
        }
        isAsked_ = false;
    }

    Outfit loading_;
    Outfit source_; /* stays loaded for as long as the player looks like that */
    Shown shown_[characterCount];
    uint64_t dressedAs_[characterCount] = {}; /* whose clothes each character got, or 0 */
    uint64_t loadedFor_ = 0;
    uint64_t waitingFor_ = 0;
    uint32_t loadStart_ = 0;
    uint32_t checkAt_ = 0;
    uint32_t dressedAt_ = 0;
    Try tried_;
    bool isAsked_ = false;
    bool isDressing_ = false;
    bool isRenewing_ = false;
    bool isLeftBehind_ = true; /* what an earlier build of the menu may have left */
    bool isStopping_ = false;
};

LookKeeper keeper;

/* --- The page -------------------------------------------------------------------------------- */

void choose(const CatalogEntry &entry) {
    const int32_t character = playerCharacter();
    if (const char *const reason = whyNot()) {
        showProblem(reason);
    } else if (character != noCharacter) {
        putModel(models, character, entry.id);
        keeper.change();
    }
}

void takeOff() {
    if (const int32_t character = playerCharacter(); character != noCharacter) {
        putModel(models, character, 0);
        keeper.change();
    }
}

extern Page looksPage;

/* Those who are built like the character, as only their face and skin fit. */
void openLooks(const Page & /*page*/) {
    static CatalogEntry entries[1600];
    static CatalogGroup groups[peopleGroup::firstAnimals];
    static Catalog catalog;
    const List<CatalogEntry> entryRoom = entries;
    const List<CatalogGroup> groupRoom = groups;
    const uint64_t own = characterModel();
    int32_t used = 0;
    int32_t groupCount = 0;
    for (const CatalogGroup &all : List<const CatalogGroup>(peopleGroups.begin(), peopleGroup::firstAnimals)) {
        const int32_t first = used;
        for (const CatalogEntry &entry : all.entries) {
            const bool fits = entry.id != own && mayChangeClothesOf(entry.id) && haveSameBody(entry.id, own);
            if (fits && used < entryRoom.size()) {
                entryRoom[used++] = entry;
            }
        }
        if (used > first) {
            groupRoom[groupCount++] = {.name = all.name, .icon = all.icon, .entries = {entries + first, used - first}};
        }
    }
    catalog = {.groups = {groups, groupCount}, .choose = choose, .areNames = true};
    catalog.open(looksPage);
}

Page looksPage = {.title = "Choose a look", .opened = openLooks, .keepsRows = true};

void writeLook(TextWriter &out) {
    const uint64_t model = lookOf(playerCharacter());
    if (const char *const name = model != 0 ? personName(model) : nullptr) {
        out.append(name);
    }
}

bool hasLook() {
    return lookOf(playerCharacter()) != 0;
}

const Setting settings[] = {
    {"borrowed_looks", models},
    {"borrowed_clothes", wearsClothes, false},
    {"borrowed_walk", walksLikeThem, false},
    {"own_clothes_1", clothes[0].numbers()},
    {"own_clothes_2", clothes[1].numbers()},
};

constexpr const OffsetId *lookNeeds =
    needs<Disguise::needs, outfitPiecesNeeds, Clothes::needs, modelInfoNeeds, menu::values::archetypeDrawable>;

constexpr Item lookItems[] = {
    Submenu("Choose a look", looksPage)
        .foundBy("face skin native")
        .shows(writeLook)
        .needs(lookNeeds)
        .disabledFor(whyNot)
        .about("Everybody who is built like you. Jason and Lucia each have their own look"),
    Toggle("Wear their clothes too", wearsClothes)
        .foundBy("outfit")
        .needs(lookNeeds)
        .onChange([] { keeper.checkSoon(); })
        .about("Your own clothes come back with your own look, or when you turn this off"),
    Toggle("Walk like them too", walksLikeThem)
        .foundBy("way style")
        .needs(needs<borrowedWalkNeeds>)
        .about("You move the way they do. Your voice stays your own"),
    Action("My own look again", takeOff)
        .needs(lookNeeds)
        .shownWhile(hasLook)
        .about("Your face, hair and body as the game made them"),
};

void frame() {
    if (areKnown(lookNeeds)) {
        keeper.update();
    }
}

} // namespace

float borrowedHeight() {
    return keeper.heightOn(playerCharacter());
}

uint64_t borrowedWalk() {
    return walksLikeThem ? lookOf(playerCharacter()) : 0;
}

constexpr Events events = {.playEnded = [] { keeper.forgetClothes(); }};

const Feature borrowedLookFeature = {
    .settings = settings,
    .init = [] { keeper.reset(); },
    .frame = frame,
    .events = &events,
    .stop =
        [] {
            walksLikeThem = false;
            return !areKnown(lookNeeds) || keeper.stop();
        },
};

const Rows borrowedLookRows = lookItems;
