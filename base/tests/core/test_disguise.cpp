#include "check.hpp"
#include "fake_wardrobe.hpp"

#include <algorithm>
#include <vector>

/* Pieces that look like others, and dressing somebody anew so that it shows. */

using namespace ol;
using test::FakeWardrobe;

namespace {

enum PieceId : uint32_t {
    OwnHead = 100,
    OwnHeadPattern = 101,
    OwnHair = 110,
    OwnLashes = 120,
    OtherHead = 200,
    OtherHeadPattern = 201,
    OtherHair = 210,
    Cap = 300,
};

constexpr uint32_t underHat = 0x612d31ea;
constexpr uint32_t skinTone = 0x0d6de047;
constexpr uint32_t colours = 0xb28c2b3f;
constexpr uint64_t stranger = 0xabcd1234;
constexpr ClothesSlot head{0x378ad10c};

/* Somebody with a head, hair and lashes, and the head and hair of a stranger. */
class People {
  public:
    People() {
        wardrobe.add(OwnHead, head);
        wardrobe.add(OwnHeadPattern, head);
        wardrobe.add(OwnHair, ClothesSlot::Hair);
        wardrobe.add(OwnLashes, ClothesSlot::Lashes);
        wardrobe.add(OtherHead, head);
        wardrobe.add(OtherHeadPattern, head);
        wardrobe.add(OtherHair, ClothesSlot::Hair);
        wardrobe.add(Cap, ClothesSlot::Hats);
        wardrobe.setPatternOf(OwnHead, OwnHeadPattern);
        wardrobe.setPictureOf(OwnHead, 1);
        wardrobe.setPictureOf(OwnHeadPattern, 2);
        wardrobe.say(OwnHead, skinTone, {7});
        wardrobe.setPictureOf(OwnHair, 3);
        wardrobe.setPictureOf(OwnHair, 4, underHat);
        wardrobe.setPictureOf(OwnLashes, 5);
        wardrobe.setPatternOf(OtherHead, OtherHeadPattern);
        wardrobe.setPictureOf(OtherHeadPattern, 20);
        wardrobe.setPictureOf(OtherHair, 21);
        wardrobe.say(OtherHair, colours, {1, 2});
        wardrobe.setOutfitOf(stranger, {OtherHead, OtherHair});
        wardrobe.wear({OwnHead, OwnHair, OwnLashes, Cap});
    }

    FakeWardrobe wardrobe;
};

using Result = Disguise::Result;

Result tryHead(List<const Disguise::Trait> traits = {}) {
    return Disguise::put(pieceOf(OwnHead), pieceOf(OtherHead), traits);
}

bool putHead() {
    return tryHead() == Result::Done;
}

bool putHair(uint32_t piece) {
    return Disguise::put(pieceOf(OwnHair), pieceOf(piece), {}) == Result::Done;
}

/* What the game keeps for itself. */
constexpr uint32_t reserve = 3000;
constexpr uint32_t plenty = 500;

/* A disguise, the note about the first one of a piece, and how many there are. */
constexpr uint32_t firstTime = 3;

void waitForClothes() {
    for (int32_t i = 0; i < 400 && Clothes::isChanging(); i++) {
        test::frame();
    }
    CHECK(!Clothes::isChanging());
}

Clothes clothes() {
    return Player::current().clothes();
}

using Ids = std::vector<uint32_t>;

} // namespace

TEST(makesAPieceLookLikeAnotherOne) {
    test::start();
    People people;
    CHECK(putHead());
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHead), 20U);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHeadPattern), 2U);
    CHECK_EQUAL(people.wardrobe.pictureOf(OtherHead), 20U);
    CHECK(Disguise::isOn(OwnHead));
    CHECK(!Disguise::isOn(OwnHair));
    CHECK_EQUAL(people.wardrobe.locks, 0);

    /* It stays the same piece for everything that looks it up or lists it. */
    CHECK(pieceOf(OwnHead).slot == head);
    ClothesPiece room[mostClothesInSlot];
    CHECK_EQUAL(clothesFor(head, MadeFor::Anyone, room).size(), 4);
}

TEST(givesAPieceItsOwnLookBack) {
    test::start();
    People people;
    const uint32_t pattern = people.wardrobe.patternOf(OwnHead);
    CHECK(putHead());
    CHECK(putHair(OtherHair));
    Disguise::remove(OwnHair);
    Disguise::remove(OwnLashes);
    CHECK(!Disguise::isOn(OwnHair));
    CHECK(Disguise::isOn(OwnHead));
    Disguise::removeAll();
    CHECK(!Disguise::isOn(OwnHead));
    CHECK_EQUAL(people.wardrobe.patternOf(OwnHead), pattern);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHead), 1U);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHair), 3U);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHair, underHat), 4U);
    uint32_t values[4];
    CHECK_EQUAL(traitOf(pieceOf(OwnHead), skinTone, values).size(), 1);
    CHECK_EQUAL(values[0], 7U);
    CHECK_EQUAL(people.wardrobe.locks, 0);
}

TEST(wearsOneLookAfterAnother) {
    test::start();
    People people;
    CHECK(putHead());
    const size_t added = people.wardrobe.addedPieces();
    CHECK(Disguise::put(pieceOf(OwnHead), pieceOf(OtherHair), {}) == Result::Done);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHead), 21U);
    CHECK_EQUAL(people.wardrobe.addedPieces(), added + 1);

    /* One from before is used again. */
    CHECK(putHead());
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHead), 20U);
    CHECK_EQUAL(people.wardrobe.addedPieces(), added + 1);
    Disguise::removeAll();
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHead), 1U);
}

TEST(hasEveryStyleOfTheDisguisedPiece) {
    test::start();
    People people;
    const ClothesPiece usual = {.id = OtherHair, .style = FakeWardrobe::usualStyle};
    CHECK(Disguise::put(pieceOf(OwnHair), usual, {}) == Result::Done);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHair), 21U);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHair, underHat), 21U);
}

TEST(hidesAPieceThatTheOtherOneDoesNotHave) {
    test::start();
    People people;
    CHECK(Disguise::put(pieceOf(OwnHair), {}, {}) == Result::Done);
    CHECK(Disguise::isOn(OwnHair));
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHair), 0U);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHair, underHat), 0U);
}

TEST(showsAnotherPieceWithOneThatShowsNothing) {
    test::start();
    People people;
    constexpr uint32_t ownBuild = 900;
    constexpr uint32_t otherBuild = 901;
    for (const uint32_t piece : {ownBuild, otherBuild}) {
        people.wardrobe.add(piece, ClothesSlot{0x1e047664});
        people.wardrobe.setPictureOf(piece, 0);
    }
    people.wardrobe.say(otherBuild, skinTone, {6});
    CHECK(Disguise::put(pieceOf(ownBuild), pieceOf(otherBuild), {}, pieceOf(OtherHair)) == Result::Done);
    CHECK_EQUAL(people.wardrobe.pictureOf(ownBuild), 21U);

    /* Of the hair it has the picture only. */
    uint32_t values[8];
    CHECK_EQUAL(traitOf(pieceOf(ownBuild), skinTone, values).size(), 1);
    CHECK_EQUAL(traitOf(pieceOf(ownBuild), colours, values).size(), 0);
}

TEST(saysWhatTheOtherOneSays) {
    test::start();
    const People people;
    const uint32_t tone[] = {9};
    const Disguise::Trait traits[] = {{.key = skinTone, .values = tone}, {.key = colours, .values = {}}};
    CHECK(Disguise::put(pieceOf(OwnHead), pieceOf(OtherHair), traits) == Result::Done);
    uint32_t values[8];
    CHECK_EQUAL(traitOf(pieceOf(OwnHead), skinTone, values).size(), 1);
    CHECK_EQUAL(values[0], 9U);
    CHECK_EQUAL(traitOf(pieceOf(OwnHead), colours, values).size(), 2);
    CHECK_EQUAL(values[1], 2U);
}

TEST(leavesAPieceAloneThatSomebodyElseChanged) {
    test::start();
    People people;
    constexpr uint32_t nowhere = 0x12345;
    people.wardrobe.setPatternOf(OwnHead, nowhere);
    CHECK(tryHead() == Result::NotPossible);
    CHECK(Disguise::put(pieceOf(Cap + 1), pieceOf(OtherHead), {}) == Result::NotPossible);
    CHECK_EQUAL(people.wardrobe.patternOf(OwnHead), nowhere);
    CHECK_EQUAL(people.wardrobe.addedPieces(), 0U);

    /* Also when it happens while the disguise is on. */
    people.wardrobe.setPatternOf(OwnHead, OwnHeadPattern);
    CHECK(putHead());
    people.wardrobe.setPictureOf(OwnHead, 50);
    people.wardrobe.setPatternOf(OwnHead, OwnHair);
    CHECK(!Disguise::isOn(OwnHead));
    Disguise::removeAll();
    CHECK_EQUAL(people.wardrobe.patternOf(OwnHead), OwnHair);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHead), 50U);
}

TEST(neverMakesTheGameMoveItsGroups) {
    test::start();
    People people;
    people.wardrobe.leaveRoomFor(firstTime - 1, reserve + plenty);
    CHECK(tryHead() == Result::NoRoomYet);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHead), 1U);
    CHECK_EQUAL(people.wardrobe.addedPieces(), 0U);
    CHECK_EQUAL(people.wardrobe.locks, 0);

    /* The last one that the game would still add without that. */
    people.wardrobe.leaveRoomFor(firstTime, reserve + plenty);
    CHECK(putHead());
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHead), 20U);
}

TEST(leavesRoomForTheGame) {
    test::start();
    People people;
    people.wardrobe.leaveRoomFor(plenty, reserve + firstTime - 1);
    CHECK(tryHead() == Result::NoRoomYet);
    CHECK_EQUAL(people.wardrobe.addedPieces(), 0U);
    people.wardrobe.leaveRoomFor(plenty, reserve + firstTime);
    CHECK(putHead());
}

TEST(needsNoRoomForADisguiseFromBefore) {
    test::start();
    People people;
    CHECK(putHead());
    Disguise::removeAll();
    people.wardrobe.leaveRoomFor(0, 0);
    CHECK(putHead());

    const uint32_t disguise = Disguise::of(OwnHead);
    Disguise::remove(OwnHead);
    Disguise::putBack(OwnHead, disguise);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHead), 20U);
    Disguise::putBack(OwnHair, disguise);
    CHECK(!Disguise::isOn(OwnHair));

    /* One that does not fit leaves it on. */
    CHECK(Disguise::put(pieceOf(OwnHead), pieceOf(OtherHair), {}) == Result::NoRoomYet);
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHead), 20U);
}

TEST(addsOnlySoManyPieces) {
    constexpr uint32_t most = 2000;
    test::start();
    People people;
    Result result = Result::Done;
    for (uint32_t tone = 0; result == Result::Done && tone < most; tone++) {
        const uint32_t tones[] = {tone};
        const Disguise::Trait traits[] = {{.key = skinTone, .values = tones}};
        result = tryHead(traits);
    }
    CHECK(result == Result::UsedUp);
    CHECK_EQUAL(people.wardrobe.addedPieces(), +most);

    /* The last one stays on, and the others work again. */
    CHECK(Disguise::isOn(OwnHead));
    const uint32_t first[] = {0};
    const Disguise::Trait traits[] = {{.key = skinTone, .values = first}};
    CHECK(tryHead(traits) == Result::Done);
}

TEST(hasNoDisguiseInANewTable) {
    test::start();
    People people;
    CHECK(putHead());
    people.wardrobe.forgetAddedPieces();
    people.wardrobe.setPatternOf(OwnHead, OwnHeadPattern);
    CHECK(!Disguise::isOn(OwnHead));
    CHECK(putHead());
    CHECK_EQUAL(people.wardrobe.pictureOf(OwnHead), 20U);
}

TEST(findsThePlainPieceOfAKind) {
    test::start();
    const People people;
    CHECK_EQUAL(rootOf(pieceOf(OwnHead)).id, +OwnHeadPattern);
    CHECK_EQUAL(rootOf(pieceOf(OwnHair)).id, +OwnHair);
    CHECK(!rootOf({}));
}

TEST(knowsThePiecesOfALoadedOutfit) {
    test::start();
    People people;
    ClothesPiece room[mostClothesOnPerson];
    const Outfit outfit = Outfit::startLoading(stranger, 0);
    const List<ClothesPiece> pieces = piecesOf(outfit, room);
    CHECK_EQUAL(pieces.size(), 2);
    CHECK_EQUAL(pieces[0].id, +OtherHead);
    CHECK_EQUAL(pieces[0].style, FakeWardrobe::usualStyle);
    CHECK(pieces[1].slot == ClothesSlot::Hair);
    CHECK_EQUAL(piecesOf(outfit, {room, 1}).size(), 1);
    people.wardrobe.isLoaded = false;
    CHECK_EQUAL(piecesOf(outfit, room).size(), 0);
    CHECK_EQUAL(piecesOf({}, room).size(), 0);
    CHECK_EQUAL(people.wardrobe.locks, 0);
}

TEST(dressesSomebodyAnew) {
    test::start();
    People people;
    const Ids worn = people.wardrobe.worn();
    CHECK(putHead());
    CHECK(clothes().renew());
    CHECK(!clothes().renew());
    waitForClothes();
    CHECK(Clothes::isRenewed());
    CHECK(people.wardrobe.worn() == worn);
    CHECK_EQUAL(people.wardrobe.shownPictureOf(OwnHead), 20U);

    /* The same pieces are the same outfit, which the game does not make a second time. */
    Disguise::removeAll();
    CHECK_EQUAL(people.wardrobe.shownPictureOf(OwnHead), 20U);
    CHECK(clothes().renew());
    waitForClothes();
    CHECK(Clothes::isRenewed());
    CHECK(people.wardrobe.worn() == worn);
    CHECK_EQUAL(people.wardrobe.styleOf(OwnLashes), FakeWardrobe::usualStyle);
    CHECK_EQUAL(people.wardrobe.shownPictureOf(OwnHead), 1U);
    CHECK_EQUAL(people.wardrobe.drafts, 0);
}

TEST(waitsForTheLastChangeBeforeItDressesSomebodyAnew) {
    test::start();
    People people;
    people.wardrobe.dressFrames = 10;
    CHECK(clothes().takeOff(ClothesSlot::Hats));
    test::frames(5);
    CHECK(clothes().pieceIn(ClothesSlot::Hats));
    CHECK(!clothes().renew());
    waitForClothes();
    CHECK(clothes().renew());
    waitForClothes();
    CHECK(!clothes().pieceIn(ClothesSlot::Hats));
}

TEST(keepsThePatternsOfWhatThePlayerWears) {
    constexpr uint32_t capPattern = 301;
    constexpr uint32_t rootPattern = 302;
    test::start();
    People people;
    people.wardrobe.add(capPattern, ClothesSlot::Hats);
    people.wardrobe.add(rootPattern, ClothesSlot::Hats);
    people.wardrobe.setPatternOf(Cap, capPattern);
    people.wardrobe.setPatternOf(capPattern, rootPattern);
    CHECK(clothes().putOn({.id = Cap, .slot = ClothesSlot::Hats}));
    waitForClothes();
    test::frames(3);
    CHECK_EQUAL(people.wardrobe.usesOf(capPattern), 1);
    CHECK_EQUAL(people.wardrobe.usesOf(rootPattern), 1);
    CHECK_EQUAL(people.wardrobe.usesOf(Cap), 0);
    CHECK_EQUAL(people.wardrobe.usesOf(OwnHeadPattern), 0);
}

TEST(saysWhenTheGameKeepsTheOldOutfit) {
    test::start();
    People people;
    const Ids worn = people.wardrobe.worn();
    CHECK(clothes().renew());
    waitForClothes();
    people.wardrobe.keepsOutfits = true;
    CHECK(putHead());
    CHECK(clothes().renew());
    waitForClothes();
    CHECK(!Clothes::isRenewed());
    CHECK(people.wardrobe.worn() == worn);
    CHECK_EQUAL(people.wardrobe.drafts, 0);
}

TEST(leavesClothesAloneThatTheGameChangedMeanwhile) {
    test::start();
    People people;
    CHECK(clothes().renew());
    waitForClothes();
    people.wardrobe.keepsOutfits = true;
    CHECK(clothes().renew());
    test::frames(5);
    people.wardrobe.setOutfitOf(stranger, {OtherHead, OtherHair});
    Player::current().wear(Outfit::startLoading(stranger, 0));
    waitForClothes();
    CHECK(people.wardrobe.worn() == Ids({OtherHead, OtherHair}));
}
