#include "check.hpp"
#include "fake_shapes.hpp"
#include "fake_wardrobe.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/people.hpp"
#include "self/body_sliders.hpp"
#include "self/model.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

/* Looking like somebody else, in pieces of their own. */

using namespace ol;
using test::FakeWardrobe;

namespace {

using Health = test::Recorded<natives::entityHealth>;

constexpr uint64_t jason = 0xfbf1dae41545b75d;
constexpr uint64_t lucia = 0x6b13b6b43f959856;
constexpr uint64_t abel = hashOf("cs_abel");
constexpr uint64_t cal = hashOf("cs_cal");
constexpr uint64_t alex = hashOf("cs_alex"); /* only has legs */
constexpr uint64_t bert = hashOf("cs_bert"); /* a head on a simple figure */
constexpr uint32_t skinTone = 0x0d6de047;
constexpr uint32_t hairColours = 0xb28c2b3f;
constexpr uint32_t shapes = 0x6b3fb5a6;
constexpr float abelsHeight = 0.9F;

/* Places in the game's table: too few for a look, and enough. */
constexpr uint32_t few = 2;
constexpr uint32_t enough = 200;
constexpr uint32_t plenty = 5000;

constexpr float jasonsHeight = 1.03F;

constexpr uint32_t jasonsWalk = 0x072b3ff4;
constexpr uint32_t luciasWalk = 0xd058819f;
constexpr uint32_t abelsWalk = 11;
constexpr uint32_t calsWalk = 12;
uint32_t walk; /* that the game was asked for last */
int32_t timesPicked;

constexpr ClothesSlot head{0x378ad10c};
constexpr ClothesSlot upperBody{0x3817131d};
constexpr ClothesSlot lowerBody{0x44925bfd};
constexpr ClothesSlot handSlot{0x9d283797};
constexpr ClothesSlot cheeks{0x12345};
constexpr ClothesSlot figure{0x23456};
constexpr ClothesSlot build{0x1e047664};
constexpr ClothesSlot chestTattoos{textKeyOf("tattoochestfull")};

enum PieceId : uint32_t {
    JasonHead = 100,
    JasonHands = 101,
    PlainHands = 102,
    JasonLashes = 103,
    JasonBeard = 104,
    JasonHair = 105,
    JasonOtherHair = 106,
    Shirt = 107,
    JasonUpper = 108,
    JasonLower = 109,
    JasonEyes = 110,
    JasonBuild = 111,
    JasonOtherBeard = 112,
    JasonTattoo = 113,
    LuciaHead = 200,
    LuciaLashes = 201,
    AbelHead = 300,
    AbelLashes = 301,
    AbelHair = 302,
    AbelCheeks = 303,
    AbelTone = 304,
    AbelUpper = 305,
    AbelLower = 306,
    CalHead = 400,
    CalTone = 401,
    CalUpper = 402,
    CalBeard = 403,
    CalBuild = 404,
    CalTattoo = 405,
    AlexLower = 500,
    BertHead = 600,
    BertFigure = 601,
    AbelsCoat = 700,
    AbelsHat = 701,
    CalsShirt = 702,
    OtherShirt = 703,
    Shoes = 704,
};

using Ids = std::vector<uint32_t>;

/* Jason with these garments on his body. */
Ids dressedIn(const Ids &garments) {
    Ids all = {JasonHead, JasonHands, JasonLashes, JasonBeard, JasonHair};
    all.insert(all.end(), garments.begin(), garments.end());
    return all;
}

/* A piece looks like its own number. */
class Town {
  public:
    /* Abel and Cal only wear something when `garments` tells what Jason wears. */
    explicit Town(const char *settings = nullptr, const Ids &garments = {}) {
        test::start(settings);
        add({JasonHead, LuciaHead, AbelHead, CalHead, BertHead}, head);
        add({JasonUpper, AbelUpper, CalUpper}, upperBody);
        add({JasonLower, AbelLower, AlexLower}, lowerBody);
        add({JasonEyes}, ClothesSlot::Eyes);
        add({BertFigure}, figure);
        add({JasonHands, PlainHands}, handSlot);
        add({JasonLashes, LuciaLashes, AbelLashes}, ClothesSlot::Lashes);
        add({JasonHair, JasonOtherHair, AbelHair}, ClothesSlot::Hair);
        add({JasonBeard}, ClothesSlot::Beard);
        add({AbelCheeks}, cheeks);
        add({AbelTone, CalTone}, ClothesSlot{textKeyOf("skintone")});
        wardrobe.sell(Shirt, ClothesSlot::TShirts, FakeWardrobe::men);
        wardrobe.setPictureOf(Shirt, Shirt);
        wardrobe.setPatternOf(JasonHands, PlainHands);
        wardrobe.say(AbelTone, skinTone, {77});
        wardrobe.say(AbelCheeks, shapes, {5, 6});
        wardrobe.say(AbelHead, shapes, {8});
        wardrobe.say(AbelHair, hairColours, {1, 2});
        wardrobe.setOutfitOf(abel, {AbelHead, AbelUpper, AbelLower, AbelLashes, AbelHair, AbelCheeks, AbelTone});
        wardrobe.say(CalTone, skinTone, {88});
        wardrobe.setOutfitOf(cal, {JasonLashes, CalHead, CalUpper, CalTone});
        wardrobe.setOutfitOf(alex, {AlexLower});
        wardrobe.setOutfitOf(bert, {BertFigure, BertHead});
        test::put(menu::addresses::personHeight, heightOf);
        describeModels();
        Health::use();
        Health::result = 100;
        if (garments.empty()) {
            play(jason, dressedIn({Shirt}));
        } else {
            dressOthers();
            wardrobe.dressFrames = 10;
            play(jason, dressedIn(garments));
        }
        test::putRest(needs<outfitNeeds>);
        test::openMenu();
        rows::choose("Clothes & looks");
    }

    void play(uint64_t model, const std::vector<uint32_t> &pieces) {
        const void *const type = archetype_;
        std::memcpy(archetype_ + modelField, &model, sizeof model);
        std::memcpy(fake::playerObject + archetypeField, &type, sizeof type);
        test::put(values::entityArchetype, archetypeField);
        test::put(values::archetypeModel, modelField);
        wardrobe.wear(pieces);
    }

    void givesCalABeard() {
        add({CalBeard, JasonOtherBeard}, ClothesSlot::Beard);
        for (const uint32_t piece : {JasonBuild, CalBuild}) {
            wardrobe.add(piece, build);
            wardrobe.setPictureOf(piece, 0);
        }
        wardrobe.say(CalBuild, shapes, {9});
        wardrobe.setOutfitOf(cal, {JasonLashes, CalHead, CalUpper, CalTone, CalBeard, CalBuild});
    }

    /* Exactly these, in any order. */
    [[nodiscard]] bool wears(const std::vector<uint32_t> &pieces) const {
        return std::ranges::is_permutation(wardrobe.worn(), pieces);
    }

    FakeWardrobe wardrobe;

  private:
    static constexpr size_t archetypeField = 0x20;
    static constexpr size_t modelField = 0x60;

    struct ModelInfo {
        uint32_t personality;
        uint32_t drawable;
    };

    struct ModelTable {
        uint32_t unknown1 = 0;
        uint32_t buckets = 1; /* the table starts here */
        uint32_t unknown2 = 0;
        uint32_t count = 0;
        const uint64_t *models = nullptr;
        uint64_t unknown3 = 0;
        const uint32_t *places = nullptr;
        uint8_t unknown4[0x38] = {};
    };

    struct ModelList {
        const ModelInfo *const *start = nullptr;
        uint32_t stride = sizeof(void *);
        uint32_t room = 0;
    };

    void dressOthers() {
        wardrobe.add(AbelsCoat, ClothesSlot::Coats);
        wardrobe.add(AbelsHat, ClothesSlot::Hats);
        wardrobe.add(CalsShirt, ClothesSlot::Shirts);
        wardrobe.sell(OtherShirt, ClothesSlot::TShirts, FakeWardrobe::men);
        wardrobe.sell(Shoes, ClothesSlot::Shoes, FakeWardrobe::men);
        wardrobe.setOutfitOf(abel, {AbelHead, AbelUpper, AbelLower, AbelHair, AbelTone, AbelsCoat, AbelsHat, Shoes});
        wardrobe.setOutfitOf(cal, {CalHead, CalUpper, CalTone, CalsShirt});
    }

    static float heightOf(uint64_t model, const Outfit *outfit, uint32_t /*seed*/, bool orUsual) {
        CHECK(outfit->isLoaded());
        CHECK(orUsual);
        return model == abel ? abelsHeight : 1.0F;
    }

    void add(const std::vector<uint32_t> &ids, ClothesSlot slot) {
        for (const uint32_t id : ids) {
            wardrobe.add(id, slot);
            wardrobe.setPictureOf(id, id);
        }
    }

    void describeModels() {
        static constexpr uint64_t models[] = {jason, lucia, abel, cal, alex, bert};
        static constexpr uint32_t places[] = {1, 2, 3, 4, 1, 1};
        static constexpr ModelInfo infos[] = {
            {.personality = jasonsWalk, .drawable = 1},
            {.personality = luciasWalk, .drawable = 2},
            {.personality = abelsWalk, .drawable = 1},
            {.personality = calsWalk, .drawable = 1},
        };
        static constexpr const ModelInfo *pointers[] = {nullptr, &infos[0], &infos[1], &infos[2], &infos[3]};
        static ModelTable table;
        static ModelList list;
        table.count = count(models);
        table.models = models;
        table.places = places;
        list.start = pointers;
        list.room = count(pointers);
        test::put(addresses::modelTable, &table.buckets);
        test::put(addresses::modelList, &list);
        test::put(menu::values::archetypeDrawable, offsetof(ModelInfo, drawable));
        test::put(
            menu::addresses::personalityOfModel,
            +[](const ModelInfo *info, uint32_t, const uint32_t *pieces, const uint32_t *tags, const void *,
                const void *, const void *, uint32_t asPlayer, uint32_t given) {
                CHECK_EQUAL(pieces[1] + tags[1] + given, 0);
                CHECK_EQUAL(asPlayer, 1);
                timesPicked++;
                return info->personality;
            });
        walk = 0;
        test::put(
            menu::addresses::pedPersonality, +[](uint32_t /*number*/, uint32_t personality) { walk = personality; });
    }

    alignas(8) uint8_t archetype_[0x80] = {};
};

void borrow(const char *name) {
    CHECK(rows::choose("Choose a look"));
    test::press(buttons::cross); /* the only group with somebody who fits */
    CHECK(rows::choose(name));
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::frames(300);
}

/* On the page where the player becomes a whole other person. */
std::string groupOfAbel() {
    for (const CatalogGroup &group : peopleGroups) {
        for (const CatalogEntry &entry : group.entries) {
            if (entry.id == abel) {
                return std::string(group.name) + " (" + std::to_string(group.entries.size()) + ")";
            }
        }
    }
    return {};
}

const Ids jasonsPieces = {JasonHead, JasonHands, JasonLashes, JasonBeard, JasonHair, Shirt};

/* The game keeps what is added to the usual height. */
constexpr size_t heightField = 0x6c;
constexpr size_t widthField = 0x5c;

void setHeight(float height) {
    const float more = height - 1.0F;
    std::memcpy(fake::playerObject + heightField, &more, sizeof more);
    std::memcpy(fake::playerObject + widthField, &more, sizeof more);
}

bool isAsTallAs(float height) {
    constexpr float same = 0.0001F;
    float more = 0.0F;
    float wider = 0.0F;
    std::memcpy(&more, fake::playerObject + heightField, sizeof more);
    std::memcpy(&wider, fake::playerObject + widthField, sizeof wider);
    return more == wider && std::fabs(1.0F + more - height) < same;
}

std::vector<uint32_t> saidBy(uint32_t piece, uint32_t key) {
    uint32_t room[8];
    const List<uint32_t> values = traitOf(pieceOf(piece), key, room);
    return {values.begin(), values.end()};
}

} // namespace

TEST(looksLikeSomebodyElseInTheirOwnPieces) {
    Town town;
    borrow("Abel");
    CHECK(town.wardrobe.worn() == jasonsPieces);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +AbelHead);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonLashes), +AbelLashes);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHair), +AbelHair);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonBeard), 0U);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHands), +PlainHands);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(Shirt), +Shirt);
    CHECK_EQUAL(town.wardrobe.drafts, 0);
    CHECK_EQUAL(town.wardrobe.locks, 0);

    /* What no single piece says: the tone of the skin on each one, and the rest on the last one. */
    CHECK(saidBy(JasonHead, skinTone) == Ids({77}));
    CHECK(saidBy(JasonHead, shapes) == Ids({8}));
    CHECK(saidBy(JasonHair, shapes) == Ids({5, 6}));
    CHECK(saidBy(JasonHair, hairColours) == Ids({1, 2}));
}

TEST(changesFromOneLookToAnotherAndBack) {
    Town town;
    borrow("Abel");
    borrow("Cal");
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +CalHead);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHair), 0U);

    /* Cal has the same lashes as Jason. */
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonLashes), +JasonLashes);
    CHECK(saidBy(JasonHead, skinTone) == Ids({88}));
    CHECK(saidBy(JasonLashes, skinTone) == Ids({88}));
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    for (const uint32_t piece : jasonsPieces) {
        CHECK_EQUAL(town.wardrobe.shownPictureOf(piece), piece);
        CHECK(!Disguise::isOn(piece));
    }
    CHECK(town.wardrobe.worn() == jasonsPieces);
    CHECK(!test::shows("My own look again"));
}

TEST(offersOnlyThoseWhoFit) {
    const Town town;
    CHECK(rows::choose("Choose a look"));
    test::press(buttons::cross);
    CHECK(test::shows("Abel"));
    CHECK(!test::shows("Lucia Caminos"));
    CHECK(!test::shows("Jason Duval"));
}

TEST(hasALookForEachCharacter) {
    Town town;
    borrow("Abel");
    town.play(lucia, {LuciaHead, LuciaLashes});
    test::frames(300);
    CHECK_EQUAL(town.wardrobe.pictureOf(LuciaHead), +LuciaHead);
    CHECK(!test::shows("My own look again"));
    town.play(jason, jasonsPieces);
    test::frames(300);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +AbelHead);
}

TEST(keepsTheLookAfterAVisitToTheBarber) {
    Town town;
    borrow("Abel");
    town.wardrobe.wear({JasonHead, JasonHands, JasonLashes, JasonOtherHair, Shirt});
    test::frames(300);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonOtherHair), +AbelHair);
}

TEST(putsASavedLookOnWithoutBeingAsked) {
    std::string saved;
    {
        const Town town;
        borrow("Abel");
        test::press(test::openCombo);
        saved = test::game.saved;
    }
    Town town(saved.c_str());
    test::frames(300);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +AbelHead);
    CHECK(town.wardrobe.worn() == jasonsPieces);
}

TEST(givesTheOwnLookBackBeforeTheMenuIsLoadedAgain) {
    Town town;
    borrow("Abel");
    test::game.host.shared->leave.isAsked = 1;
    test::frames(300);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +JasonHead);
    CHECK(town.wardrobe.worn() == jasonsPieces);
    CHECK(!Disguise::isOn(JasonHead));
    test::game.host.shared->leave.isAsked = 0;
}

TEST(nobodyLosesAPartOfTheBody) {
    Town town;
    const Ids whole = {JasonHead, JasonUpper, JasonLower, JasonHands, JasonEyes, JasonLashes, JasonBeard, JasonHair};
    town.play(jason, whole);
    borrow("Alex");
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonLower), +AlexLower);
    for (const uint32_t piece : {JasonHead, JasonUpper, JasonEyes}) {
        CHECK_EQUAL(town.wardrobe.shownPictureOf(piece), piece);
    }
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHands), +PlainHands);
    for (const uint32_t piece : {JasonLashes, JasonBeard, JasonHair}) {
        CHECK_EQUAL(town.wardrobe.shownPictureOf(piece), 0U);
    }
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    for (const uint32_t piece : whole) {
        CHECK_EQUAL(town.wardrobe.shownPictureOf(piece), piece);
    }
}

TEST(refusesThoseWithoutABodyOfTheirOwn) {
    Town town;
    borrow("Bert");
    CHECK_EQUAL(test::game.message, std::string("This one is made too simply to copy. Choose somebody else."));
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +JasonHead);
    CHECK(!test::shows("My own look again"));

    /* The look from before stays. */
    borrow("Abel");
    borrow("Bert");
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +AbelHead);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonBeard), 0U);
    CHECK(test::shows("My own look again"));
}

TEST(waitsUntilTheGameHasRoom) {
    Town town;
    town.wardrobe.leaveRoomFor(few, plenty);
    borrow("Abel");
    CHECK_EQUAL(test::game.message, std::string("Your new look comes in a moment."));
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +JasonHead);
    for (const uint32_t piece : jasonsPieces) {
        CHECK(!Disguise::isOn(piece));
    }

    /* It says so only once. */
    test::game.message.clear();
    test::frames(300);
    CHECK_EQUAL(test::game.message, std::string());
    town.wardrobe.leaveRoomFor(enough, plenty);
    test::frames(150);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +AbelHead);
    CHECK_EQUAL(test::game.message, std::string("Only your look is different now."));
}

TEST(keepsTheLookFromBeforeWhileItWaits) {
    Town town;
    borrow("Abel");
    town.wardrobe.leaveRoomFor(few, plenty);
    borrow("Cal");
    CHECK_EQUAL(town.wardrobe.pictureOf(JasonHead), +AbelHead);
    CHECK_EQUAL(town.wardrobe.pictureOf(JasonHair), +AbelHair);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +AbelHead);

    /* The player can still choose something else. */
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +JasonHead);
    town.wardrobe.leaveRoomFor(enough, plenty);
    test::frames(300);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +JasonHead);
}

TEST(saysWhenThereWereTooManyLooks) {
    Town town;
    borrow("Abel");
    Disguise::Result result = Disguise::Result::Done;
    for (uint32_t tone = 0; result == Disguise::Result::Done; tone++) {
        const uint32_t tones[] = {tone};
        const Disguise::Trait traits[] = {{.key = skinTone, .values = tones}};
        result = Disguise::put(pieceOf(Shirt), pieceOf(Shirt), traits);
    }
    CHECK(result == Disguise::Result::UsedUp);
    borrow("Cal");
    CHECK_EQUAL(test::game.message, std::string("You cannot have more new looks until you restart the game."));
    CHECK_EQUAL(town.wardrobe.pictureOf(JasonHead), +AbelHead);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +AbelHead);
}

TEST(isAsTallAsThem) {
    Town town;
    setHeight(jasonsHeight);
    test::frames(3);
    CHECK(isAsTallAs(jasonsHeight));
    borrow("Abel");
    CHECK(isAsTallAs(abelsHeight));
    setHeight(jasonsHeight); /* such as after a change of clothes */
    test::frames(3);
    CHECK(isAsTallAs(abelsHeight));
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    CHECK(isAsTallAs(jasonsHeight));

    borrow("Abel");
    test::game.host.shared->leave.isAsked = 1;
    test::frames(300);
    CHECK(isAsTallAs(jasonsHeight));
    test::game.host.shared->leave.isAsked = 0;
}

TEST(saysWhenAnotherModOwnsThePieces) {
    Town town;
    constexpr uint32_t nowhere = 0x999;
    for (const uint32_t piece : jasonsPieces) {
        town.wardrobe.setPatternOf(piece, nowhere);
    }
    borrow("Abel");
    CHECK_EQUAL(test::game.message, std::string("The game or another mod does not let your looks change now."));
    CHECK_EQUAL(town.wardrobe.patternOf(JasonHead), nowhere);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +JasonHead);
}

TEST(waitsWhileThePlayerIsAWholeOtherPerson) {
    Town town;
    borrow("Cal");
    CHECK(rows::choose("Choose a character"));
    CHECK(rows::choose(groupOfAbel().c_str()));
    CHECK(rows::choose("Abel"));
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::frames(300);
    CHECK(hasOtherModel());
    const Ids abelsPieces = {AbelHead, AbelUpper, AbelLower, AbelHair, AbelLashes, AbelCheeks, AbelTone};
    CHECK_EQUAL(town.wardrobe.worn().size(), abelsPieces.size());
    for (const uint32_t piece : abelsPieces) {
        CHECK_EQUAL(town.wardrobe.shownPictureOf(piece), piece);
    }
    CHECK(rows::select("Choose a look"));
    test::press(buttons::cross);
    CHECK(test::shows("You are somebody else now. Choose \"Back to my character\" first."));
}

TEST(showsTheirBeardOnSomebodyCleanShaven) {
    Town town;
    town.givesCalABeard();
    const Ids shaven = {JasonHead, JasonHands, JasonLashes, JasonHair, JasonBuild, Shirt};
    town.play(jason, shaven);
    borrow("Cal");
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonBuild), +CalBeard);
    CHECK(saidBy(JasonBuild, shapes) == Ids({9}));
    CHECK(town.wears(shaven)); /* and so in a save */

    /* Abel has none. */
    borrow("Abel");
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonBuild), 0U);
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonBuild), 0U);
    CHECK(town.wears(shaven));
}

TEST(keepsABeardThatThePlayerGetsMeanwhile) {
    Town town;
    town.givesCalABeard();
    town.play(jason, {JasonHead, JasonHands, JasonLashes, JasonHair, JasonBuild, Shirt});
    borrow("Cal");
    const Ids bearded = {JasonHead, JasonHands, JasonLashes, JasonHair, JasonBuild, Shirt, JasonOtherBeard};
    town.wardrobe.wear(bearded);
    test::frames(300);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonOtherBeard), +CalBeard);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonBuild), 0U);
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    CHECK(town.wears(bearded));
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonOtherBeard), +JasonOtherBeard);
}

TEST(hidesTheTattoosOfThePlayer) {
    Town town;
    for (const uint32_t tattoo : {JasonTattoo, CalTattoo}) {
        town.wardrobe.sell(tattoo, chestTattoos, FakeWardrobe::men, FakeWardrobe::body, FakeWardrobe::tattoo);
        town.wardrobe.setPictureOf(tattoo, tattoo);
    }
    town.wardrobe.setOutfitOf(cal, {JasonLashes, CalHead, CalUpper, CalTone, CalTattoo});
    town.play(jason, {JasonHead, JasonHands, JasonLashes, JasonBeard, JasonHair, Shirt, JasonTattoo});
    borrow("Abel");
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonTattoo), 0U);
    borrow("Cal");
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonTattoo), +CalTattoo);
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonTattoo), +JasonTattoo);
}

void wearTheirClothesToo() {
    CHECK(rows::choose("Wear their clothes too"));
    test::frames(300);
}

TEST(wearsTheirClothesToo) {
    Town town(nullptr, {Shirt, Shoes});
    borrow("Abel");
    CHECK(town.wears(dressedIn({Shirt, Shoes})));
    wearTheirClothesToo();
    CHECK(town.wears(dressedIn({AbelsCoat, AbelsHat, Shoes})));
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +AbelHead);

    /* And those of the next one. */
    borrow("Cal");
    CHECK_EQUAL(test::game.message, std::string("You look like them now, and wear their clothes."));
    CHECK(town.wears(dressedIn({CalsShirt})));

    CHECK(rows::choose("My own look again"));
    test::frames(300);
    CHECK(town.wears(dressedIn({Shirt, Shoes})));
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +JasonHead);
}

TEST(givesTheOwnClothesBackWhenTheSwitchGoesOff) {
    Town town(nullptr, {Shirt, Shoes});
    borrow("Abel");
    wearTheirClothesToo();
    wearTheirClothesToo();
    CHECK(town.wears(dressedIn({Shirt, Shoes})));
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +AbelHead);
}

TEST(keepsWhatThePlayerChangesOfTheirClothes) {
    Town town(nullptr, {Shirt, Shoes});
    borrow("Abel");
    wearTheirClothesToo();
    const Ids changed = dressedIn({OtherShirt, AbelsHat, Shoes});
    town.wardrobe.wear(changed);
    test::frames(300);
    CHECK(town.wears(changed));

    /* Also after a time as Lucia, who has no look. */
    town.play(lucia, {LuciaHead, LuciaLashes});
    test::frames(300);
    CHECK(town.wears({LuciaHead, LuciaLashes}));
    town.play(jason, changed);
    test::frames(300);
    CHECK(town.wears(changed));
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    CHECK(town.wears(dressedIn({Shirt, Shoes})));
}

/* What the menu wrote down when the player saved and closed the game with Abel's clothes on. */
std::string savedAsAbel() {
    const Town town(nullptr, {Shirt, Shoes});
    borrow("Abel");
    wearTheirClothesToo();
    test::press(test::openCombo);
    return test::game.saved;
}

TEST(knowsTheOwnClothesAfterAStart) {
    const std::string saved = savedAsAbel();
    Town town(saved.c_str(), {OtherShirt, AbelsHat, Shoes});
    test::frames(300);
    CHECK(town.wears(dressedIn({OtherShirt, AbelsHat, Shoes})));
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    CHECK(town.wears(dressedIn({Shirt, Shoes})));
}

TEST(wearsTheirClothesAgainAfterAnOlderSave) {
    const std::string saved = savedAsAbel();
    Town town(saved.c_str(), {OtherShirt, Shoes});
    test::frames(300);
    CHECK(town.wears(dressedIn({AbelsCoat, AbelsHat, Shoes})));
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    CHECK(town.wears(dressedIn({OtherShirt, Shoes})));
}

TEST(nobodyIsUndressedByALookWithoutClothes) {
    Town town(nullptr, {Shirt, Shoes});
    town.wardrobe.setOutfitOf(abel, {AbelHead, AbelUpper, AbelLower, AbelHair, AbelTone});
    wearTheirClothesToo();
    borrow("Abel");
    CHECK(town.wears(dressedIn({Shirt, Shoes})));
    CHECK_EQUAL(town.wardrobe.shownPictureOf(JasonHead), +AbelHead);
}

TEST(walksLikeThemToo) {
    Town town;
    borrow("Abel");
    CHECK_EQUAL(walk, 0);
    CHECK(rows::choose("Walk like them too"));
    test::frames(2);
    CHECK_EQUAL(walk, abelsWalk);
    const int32_t picked = timesPicked;
    test::frames(240);
    CHECK_EQUAL(timesPicked, picked); /* not another one all the time */
    borrow("Cal");
    CHECK_EQUAL(walk, calsWalk);
    CHECK(rows::choose("My own look again"));
    test::frames(2);
    CHECK_EQUAL(walk, jasonsWalk);
    borrow("Abel");
    CHECK_EQUAL(walk, abelsWalk);
    CHECK(rows::choose("Walk like them too"));
    test::frames(2);
    CHECK_EQUAL(walk, jasonsWalk);
}

TEST(walksLikeTheOtherCharacter) {
    Town town;
    test::press(buttons::circle);
    CHECK(rows::choose("Player"));
    CHECK(rows::choose("Run & jump"));
    CHECK(rows::choose("Walk like the other character"));
    test::frames(2);
    CHECK_EQUAL(walk, luciasWalk);
    CHECK(rows::choose("Walk like the other character"));
    test::frames(2);
    CHECK_EQUAL(walk, jasonsWalk);
}

/* --- The shape of the body ------------------------------------------------------------------- */

namespace {

constexpr uint32_t fatBelly = 0xefc858c0;
constexpr uint32_t fatBack = 0x722b3991;
constexpr uint32_t biceps = 0xc0fd5915;
constexpr float full = 0.6F;

/* Abel has a fat belly and back, and Cal a fat back and strong arms. */
class TownWithBodies : public Town {
  public:
    TownWithBodies() {
        wardrobe.say(AbelCheeks, shapes, {fatBelly, fatBack});
        wardrobe.say(CalTone, shapes, {fatBack, biceps});
        body_.make(jason, {{fatBelly, 0.0F}, {fatBack, 0.0F}, {biceps, 0.0F}});
        now_ = &body_;
        wardrobe.dressed = shape;
    }

    [[nodiscard]] bool hasBody(float belly, float back, float arms) {
        return body_[fatBelly] == belly && body_[fatBack] == back && body_[biceps] == arms;
    }

  private:
    /* The game only sets what the clothes tell, and leaves everything else as it was. */
    static void shape() {
        for (const uint32_t piece : jasonsPieces) {
            for (const uint32_t name : saidBy(piece, shapes)) {
                if (name == fatBelly || name == fatBack || name == biceps) {
                    (*now_)[name] = full;
                }
            }
        }
    }

    static inline FakeShapes *now_;
    FakeShapes body_;
};

} // namespace

TEST(keepsNothingOfTheBodyFromBefore) {
    TownWithBodies town;
    borrow("Abel");
    CHECK(town.hasBody(full, full, 0.0F));
    borrow("Cal");
    CHECK(town.hasBody(0.0F, full, full));
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    CHECK(town.hasBody(0.0F, 0.0F, 0.0F));
}

TEST(keepsTheSlidersWithABorrowedBody) {
    constexpr float more = 0.2F;
    TownWithBodies town;
    bodyNow[BodySlider::BellyFat] = 20;
    borrow("Abel");
    CHECK(town.hasBody(full + more, full, 0.0F));
    borrow("Cal");
    CHECK(town.hasBody(more, full, full));
    CHECK(rows::choose("My own look again"));
    test::frames(300);
    CHECK(town.hasBody(more, 0.0F, 0.0F));
}

TEST(givesTheOwnBodyBackBeforeTheMenuIsLoadedAgain) {
    TownWithBodies town;
    borrow("Abel");
    test::game.host.shared->leave.isAsked = 1;
    test::frames(300);
    CHECK(town.hasBody(0.0F, 0.0F, 0.0F));
    test::game.host.shared->leave.isAsked = 0;
}
