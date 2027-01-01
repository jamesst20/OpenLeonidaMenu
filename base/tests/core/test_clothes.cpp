#include <iterator>

#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_own_armour.hpp"
#include "fake_wardrobe.hpp"

/* What people wear, and how it is changed. */

using namespace ol;
using test::FakeOwnArmour;
using test::FakeWardrobe;

namespace {

enum PieceId : uint32_t {
    Cap = 10,
    Beret = 11,
    Bonnet = 12,
    Tee = 20,
    Blouse = 21,
    Chinos = 30,
    Jeans = 31,
    Gown = 40,
    Rose = 50,
    Swallow = 51,
    Goatee = 60,
    Nose = 70,
    Shirt = 80,
    Blazer = 81,
    Protector = 90,
    Plates = 91,
    Corselet = 92,
    Harness = 93,
};

/* Some shops, for a man in a cap, a T-shirt and chinos. */
class Town {
  public:
    Town() {
        wardrobe.sell(Cap, ClothesSlot::Hats, FakeWardrobe::men);
        wardrobe.sell(Beret, ClothesSlot::Hats, FakeWardrobe::men);
        wardrobe.sell(Bonnet, ClothesSlot::Hats, FakeWardrobe::women);
        wardrobe.sell(Tee, ClothesSlot::TShirts, FakeWardrobe::men);
        wardrobe.sell(Blouse, ClothesSlot::TShirts, FakeWardrobe::women);
        wardrobe.sell(Chinos, ClothesSlot::Trousers, FakeWardrobe::men);
        wardrobe.sell(Jeans, ClothesSlot::Trousers, FakeWardrobe::women);
        wardrobe.sell(Gown, ClothesSlot::Dresses, FakeWardrobe::women);
        wardrobe.sell(Rose, ClothesSlot{textKeyOf("tattoolegkneelt")}, 0, FakeWardrobe::body, FakeWardrobe::tattoo);
        wardrobe.sell(Swallow, ClothesSlot{99}, 0, FakeWardrobe::body, FakeWardrobe::tattoo);
        wardrobe.sell(Shirt, ClothesSlot::Shirts, FakeWardrobe::men);
        wardrobe.sell(Blazer, ClothesSlot::Jackets, FakeWardrobe::men);
        wardrobe.add(Goatee, ClothesSlot::Beard);
        wardrobe.add(Nose, ClothesSlot{98});
        wardrobe.wear({Nose, Cap, Tee, Chinos});
    }

    FakeWardrobe wardrobe;
};

Clothes clothes() {
    return Player::current().clothes();
}

std::vector<uint32_t> idsOf(List<const ClothesPiece> pieces) {
    std::vector<uint32_t> ids;
    std::ranges::transform(pieces, std::back_inserter(ids), &ClothesPiece::id);
    std::ranges::sort(ids);
    return ids;
}

using Ids = std::vector<uint32_t>;

} // namespace

TEST(listsClothesForASlot) {
    test::start();
    const Town town;
    ClothesPiece room[mostClothesInSlot];
    const List<ClothesPiece> hats = clothesFor(ClothesSlot::Hats, MadeFor::Anyone, room);
    CHECK(idsOf(hats) == Ids({Cap, Beret, Bonnet}));
    CHECK(hats[0].madeFor == MadeFor::Men);
    CHECK(hats[2].madeFor == MadeFor::Women);
    CHECK(hats[2].slot == ClothesSlot::Hats);
    CHECK(idsOf(clothesFor(ClothesSlot::Hats, MadeFor::Men, room)) == Ids({Cap, Beret}));
    CHECK_EQUAL(clothesFor(ClothesSlot::Hats, MadeFor::Anyone, {room, 2}).size(), 2);

    /* No shop has these. */
    CHECK(idsOf(clothesFor(ClothesSlot::Beard, MadeFor::Men, room)) == Ids({Goatee}));
    CHECK_EQUAL(clothesFor(ClothesSlot::Gloves, MadeFor::Men, room).size(), 0);
}

TEST(listsNothingThatIsOnlyMadeForTheOthers) {
    test::start();
    FakeWardrobe wardrobe;
    wardrobe.sell(Cap, ClothesSlot::Hats, FakeWardrobe::men);
    ClothesPiece room[4];
    CHECK_EQUAL(clothesFor(ClothesSlot::Hats, MadeFor::Women, room).size(), 0);
    CHECK_EQUAL(clothesFor(ClothesSlot::Hats, MadeFor::Men, room).size(), 1);
    CHECK_EQUAL(clothesFor(ClothesSlot::Hats, MadeFor::Anyone, room).size(), 1);
}

TEST(listsTattoosByArea) {
    test::start();
    const Town town;
    ClothesPiece room[mostClothesInSlot];
    CHECK(idsOf(tattoosFor(TattooArea::LeftLeg, room)) == Ids({Rose}));
    CHECK(idsOf(tattoosFor(TattooArea::Other, room)) == Ids({Swallow}));
    CHECK_EQUAL(tattoosFor(TattooArea::Back, room).size(), 0);
    CHECK(tattooAreaOf(pieceOf(Rose)) == TattooArea::LeftLeg);
    CHECK(!pieceOf(12345));
    CHECK(tattooAreaOf({.id = Cap, .slot = ClothesSlot::Hats}) == TattooArea::None);
}

TEST(knowsWhatSomebodyWears) {
    test::start();
    const Town town;
    CHECK_EQUAL(clothes().pieceIn(ClothesSlot::Hats).id, uint32_t{Cap});
    CHECK(!clothes().pieceIn(ClothesSlot::Gloves));
    CHECK(clothes().madeFor() == MadeFor::Men);
    ClothesPiece room[mostClothesOnPerson];
    CHECK(idsOf(clothes().pieces(room)) == Ids({Cap, Tee, Chinos, Nose}));
    CHECK_EQUAL(clothes().pieces({room, 1}).size(), 1);
}

TEST(replacesWhatIsInTheSlot) {
    test::start();
    const Town town;
    CHECK(clothes().putOn({.id = Beret, .slot = ClothesSlot::Hats}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Beret, Tee, Chinos, Nose}));
    CHECK_EQUAL(town.wardrobe.styleOf(Beret), FakeWardrobe::usualStyle);
    CHECK_EQUAL(town.wardrobe.drafts, 0);

    CHECK(clothes().takeOff(ClothesSlot::Hats));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Nose}));
}

TEST(wearsAPieceInAWayThatItHas) {
    constexpr uint32_t rolledUp = 5;
    constexpr uint32_t hoodUp = textKeyOf("hoodup");
    constexpr uint32_t shortSleeves = 0xd0e9dcbf;
    const auto styleOfShirt = [](const Ids &styles) {
        test::start();
        Town town;
        town.wardrobe.setStylesOf(Shirt, styles);
        CHECK(clothes().putOn(pieceOf(Shirt)));
        test::frames(3);
        return town.wardrobe.styleOf(Shirt);
    };
    CHECK_EQUAL(styleOfShirt({hoodUp, rolledUp}), rolledUp);
    CHECK_EQUAL(styleOfShirt({rolledUp, shortSleeves}), shortSleeves);
    CHECK_EQUAL(styleOfShirt({rolledUp, FakeWardrobe::usualStyle, shortSleeves}), FakeWardrobe::usualStyle);
    CHECK_EQUAL(styleOfShirt({hoodUp}), hoodUp);
    CHECK_EQUAL(styleOfShirt({}), FakeWardrobe::usualStyle);
}

TEST(keepsTheWayThatSomebodyPicked) {
    constexpr uint32_t rolledUp = 5;
    constexpr uint32_t buttoned = 6;
    test::start();
    Town town;
    town.wardrobe.setStylesOf(Shirt, {rolledUp, buttoned});
    ClothesPiece shirt = pieceOf(Shirt);
    shirt.style = buttoned;
    CHECK(clothes().putOn(shirt));
    test::frames(3);
    CHECK_EQUAL(town.wardrobe.styleOf(Shirt), buttoned);
}

TEST(coversTheBodyWhenNothingIsUnderAShirt) {
    constexpr uint32_t shortSleeves = 0xd0e9dcbf;
    constexpr uint32_t buttoned = 6;
    test::start();
    Town town;
    town.wardrobe.setStylesOf(Shirt, {shortSleeves, buttoned});
    town.wardrobe.setTagsOfStyle(Shirt, shortSleeves, {FakeWardrobe::open});
    const auto styleAfter = [&](const ClothesPiece &shirt, List<const ClothesSlot> takeOff) {
        town.wardrobe.wear({Nose, Tee, Chinos});
        CHECK(clothes().change({&shirt, 1}, takeOff));
        test::frames(3);
        return town.wardrobe.styleOf(Shirt);
    };
    constexpr ClothesSlot tee = ClothesSlot::TShirts;
    const ClothesPiece shirt = pieceOf(Shirt);
    CHECK_EQUAL(styleAfter(shirt, {}), shortSleeves);
    CHECK_EQUAL(styleAfter(shirt, {&tee, 1}), buttoned);

    ClothesPiece picked = shirt;
    picked.style = shortSleeves;
    CHECK_EQUAL(styleAfter(picked, {&tee, 1}), shortSleeves);
}

TEST(looksAtWhatIsPutOnUnderAShirtAtTheSameTime) {
    constexpr uint32_t buttoned = 6;
    test::start();
    Town town;
    town.wardrobe.setStylesOf(Shirt, {FakeWardrobe::usualStyle, buttoned});
    town.wardrobe.setTagsOfStyle(Shirt, FakeWardrobe::usualStyle, {FakeWardrobe::open});
    town.wardrobe.wear({Nose, Chinos});
    const ClothesPiece both[] = {pieceOf(Shirt), pieceOf(Tee)};
    CHECK(clothes().change(both, {}));
    test::frames(3);
    CHECK_EQUAL(town.wardrobe.styleOf(Shirt), FakeWardrobe::usualStyle);
}

TEST(knowsWhatIsAlwaysOpen) {
    constexpr uint32_t buttoned = 6;
    test::start();
    Town town;
    town.wardrobe.setStylesOf(Shirt, {FakeWardrobe::usualStyle});
    town.wardrobe.setTagsOfStyle(Shirt, FakeWardrobe::usualStyle, {FakeWardrobe::open});
    town.wardrobe.setStylesOf(Blazer, {FakeWardrobe::usualStyle, buttoned});
    town.wardrobe.setTagsOfStyle(Blazer, FakeWardrobe::usualStyle, {FakeWardrobe::open});
    CHECK(clothes().isCoveredBy(pieceOf(Shirt))); /* over the T-shirt */
    town.wardrobe.wear({Nose, Chinos});
    CHECK(!clothes().isCoveredBy(pieceOf(Shirt)));
    CHECK(clothes().isCoveredBy(pieceOf(Blazer)));
    CHECK(clothes().isCoveredBy(pieceOf(Tee)));
}

TEST(knowsTheMainColour) {
    test::start();
    Town town;
    town.wardrobe.setColourOf(Tee, ClothesColour::White);
    CHECK(mainColourOf(pieceOf(Tee)) == ClothesColour::White);
    CHECK(mainColourOf(pieceOf(Cap)) == ClothesColour::Unknown);
    CHECK(mainColourOf({}) == ClothesColour::Unknown);
}

TEST(takesAMissingColourFromGarmentsWithTheSameText) {
    constexpr uint32_t first = 400;
    constexpr uint32_t count = 4;
    test::start();
    Town town;
    for (uint32_t id = first; id < first + count; id++) {
        town.wardrobe.sell(id, ClothesSlot::TShirts, FakeWardrobe::men);
        town.wardrobe.name(id, "Shirt", "Ivory");
    }
    town.wardrobe.setColourOf(first + 1, ClothesColour::Pink);
    CHECK(likelyColourOf(pieceOf(first)) == ClothesColour::Pink);
    town.wardrobe.setColourOf(first + 2, ClothesColour::White);
    town.wardrobe.setColourOf(first + 3, ClothesColour::White);
    CHECK(mainColourOf(pieceOf(first)) == ClothesColour::Unknown);
    CHECK(likelyColourOf(pieceOf(first)) == ClothesColour::White);
    CHECK(likelyColourOf(pieceOf(first + 1)) == ClothesColour::Pink); /* its own */
    CHECK(likelyColourOf({}) == ClothesColour::Unknown);
}

TEST(knowsWhatHidesTheHead) {
    constexpr uint32_t pulledUp = 6;
    constexpr auto face = static_cast<uint32_t>(HeadPart::Face);
    test::start();
    Town town;
    town.wardrobe.setTagsOf(Beret, {1, static_cast<uint32_t>(HeadPart::Hair)});
    town.wardrobe.setStylesOf(Cap, {FakeWardrobe::usualStyle, pulledUp});
    town.wardrobe.setTagsOfStyle(Cap, pulledUp, {face});
    CHECK(hides(pieceOf(Beret), HeadPart::Hair));
    CHECK(!hides(pieceOf(Beret), HeadPart::Face));
    ClothesPiece cap = pieceOf(Cap);
    CHECK(!hides(cap, HeadPart::Face));
    cap.style = pulledUp;
    CHECK(hides(cap, HeadPart::Face));
}

TEST(knowsWhichBottomsShoesTakeOff) {
    enum ShoeId : uint32_t { Sneakers = 90, Crossers = 91, KneeHighs = 92 };
    test::start();
    Town town;
    for (const uint32_t shoes : {Sneakers, Crossers, KneeHighs}) {
        town.wardrobe.sell(shoes, ClothesSlot::Shoes, FakeWardrobe::men);
    }
    town.wardrobe.setFamilyOf(Crossers, FakeWardrobe::motocrossBoots);
    town.wardrobe.setFamilyOf(KneeHighs, FakeWardrobe::kneeHighBoots);
    CHECK(goesWith(pieceOf(Sneakers), ClothesSlot::Trousers));
    CHECK(!goesWith(pieceOf(Crossers), ClothesSlot::Trousers));
    CHECK(!goesWith(pieceOf(Crossers), ClothesSlot::Shorts));
    CHECK(!goesWith(pieceOf(KneeHighs), ClothesSlot::Trousers));
    CHECK(goesWith(pieceOf(KneeHighs), ClothesSlot::Shorts));
    CHECK(goesWith(pieceOf(KneeHighs), ClothesSlot::Skirts));
}

TEST(waitsForClothesToLoad) {
    test::start();
    Town town;
    town.wardrobe.isLoaded = false;
    CHECK(clothes().putOn({.id = Beret, .slot = ClothesSlot::Hats, .style = 5}));
    test::frames(3);
    CHECK_EQUAL(clothes().pieceIn(ClothesSlot::Hats).id, uint32_t{Cap});
    CHECK(Clothes::isChanging());
    CHECK(!clothes().takeOff(ClothesSlot::Hats)); /* one change at a time */
    town.wardrobe.isLoaded = true;
    test::frame();
    CHECK(!Clothes::isChanging());
    CHECK_EQUAL(town.wardrobe.styleOf(Beret), 5U);

    /* It gives up after some time. */
    town.wardrobe.isLoaded = false;
    CHECK(clothes().takeOff(ClothesSlot::Hats));
    test::frames(302);
    CHECK_EQUAL(town.wardrobe.drafts, 0);
    CHECK_EQUAL(clothes().pieceIn(ClothesSlot::Hats).id, uint32_t{Beret});
}

TEST(neverLeavesSomebodyWithoutClothes) {
    test::start();
    Town town;
    CHECK(clothes().takeOff(ClothesSlot::Trousers));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Nose}));

    town.wardrobe.wear({Nose, Gown});
    CHECK(clothes().takeOff(ClothesSlot::Dresses));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Blouse, Jeans, Nose}));
    CHECK(clothes().putOn({.id = Gown, .slot = ClothesSlot::Dresses}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Gown, Nose}));

    /* A top replaces a dress, and then something is missing. */
    CHECK(clothes().putOn({.id = Blouse, .slot = ClothesSlot::TShirts}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Blouse, Jeans, Nose}));
}

TEST(buildsAnOutfitPieceByPieceAfterTakingEverythingOff) {
    test::start();
    Town town;
    town.wardrobe.sell(3, ClothesSlot::Hair, FakeWardrobe::men, FakeWardrobe::body);
    town.wardrobe.wear({Nose, 3, Tee, Chinos});
    CHECK(clothes().strip());
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({3, Nose}));

    /* Putting on a top does not bring back the trousers that were taken off. */
    CHECK(clothes().putOn({.id = Shirt, .slot = ClothesSlot::Shirts}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({3, Nose, Shirt}));
    CHECK(clothes().putOn({.id = Chinos, .slot = ClothesSlot::Trousers}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({3, Chinos, Nose, Shirt}));
}

TEST(stripsEveryGarmentSlot) {
    test::start();
    test::FakeWardrobe wardrobe;
    wardrobe.add(1, ClothesSlot::Undies);
    wardrobe.add(2, ClothesSlot::Towel);
    wardrobe.add(3, ClothesSlot::Aprons);
    wardrobe.add(4, ClothesSlot::BackPacks);
    wardrobe.sell(5, ClothesSlot::Hair, FakeWardrobe::men, FakeWardrobe::body);
    wardrobe.wear({1, 2, 3, 4, 5});
    CHECK(clothes().strip());
    test::frame();
    CHECK(wardrobe.worn() == Ids({5}));
    /* Already naked: strip does nothing. */
    CHECK(!clothes().strip());
    CHECK_EQUAL(wardrobe.drafts, 0);
}

TEST(underwearDoesNotCountAsTrousersOrTakeOffADress) {
    constexpr uint32_t boxers = 85;
    constexpr uint32_t briefs = 86;
    test::start();
    Town town;
    town.wardrobe.sell(boxers, ClothesSlot::Underwear, FakeWardrobe::men);
    town.wardrobe.sell(briefs, ClothesSlot::Undies, FakeWardrobe::women);

    /* With keepDressed on, taking off trousers does not leave someone in underwear. */
    town.wardrobe.wear({Nose, Tee, Chinos, boxers});
    CHECK(clothes().takeOff(ClothesSlot::Trousers));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Nose, boxers}));

    /* With keepDressed off, trousers come off and underwear stays. */
    CHECK(clothes().takeOff(ClothesSlot::Trousers, false));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Tee, Nose, boxers}));

    /* Putting on underwear or undies does not take off a dress. */
    town.wardrobe.wear({Nose, Gown});
    CHECK(clothes().putOn({.id = briefs, .slot = ClothesSlot::Undies}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Gown, Nose, briefs}));

    town.wardrobe.wear({Nose, Gown});
    CHECK(clothes().putOn({.id = boxers, .slot = ClothesSlot::Underwear}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Gown, Nose, boxers}));
}

TEST(putsSomethingUnderAJacket) {
    test::start();
    Town town;
    town.wardrobe.wear({Nose, Shirt, Chinos});
    CHECK(clothes().putOn({.id = Blazer, .slot = ClothesSlot::Jackets}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Nose, Blazer}));
    CHECK(clothes().putOn({.id = Shirt, .slot = ClothesSlot::Shirts}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Nose, Shirt}));
}

TEST(keepsAWholeOutfitTogether) {
    test::start();
    Town town;
    town.wardrobe.wear({Nose, Tee, Chinos});
    const ClothesPiece outfit[] = {
        {.id = Shirt, .slot = ClothesSlot::Shirts},
        {.id = Blazer, .slot = ClothesSlot::Jackets},
    };
    CHECK(clothes().change(outfit, {}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Nose, Shirt, Blazer}));
}

namespace {

/* A town that also sells what is worn on a motocross track. Its protector goes with nothing else. */
class RaceTown {
  public:
    enum RaceId : uint32_t {
        Jersey = 100,
        Leathers = 101,
        RaceBoots = 102,
        Vest = 103,
        Bermudas = 104,
        Sneakers = 105
    };

    RaceTown() {
        FakeWardrobe &wardrobe = town.wardrobe;
        wardrobe.sell(Protector, ClothesSlot::BodyArmour, FakeWardrobe::men);
        wardrobe.sell(Vest, ClothesSlot::BodyArmour, FakeWardrobe::men);
        wardrobe.sell(Bermudas, ClothesSlot::Shorts, FakeWardrobe::men);
        wardrobe.sell(Sneakers, ClothesSlot::Shoes, FakeWardrobe::men);
        wardrobe.setStylesOf(Protector, {FakeWardrobe::usualStyle});
        wardrobe.setKindOfStyle(Protector, FakeWardrobe::usualStyle, race);
        for (const ClothesSlot slot : {ClothesSlot::TShirts, ClothesSlot::Trousers, ClothesSlot::Shorts,
                                       ClothesSlot::Shoes, ClothesSlot::Overalls}) {
            wardrobe.setClash(race, static_cast<uint32_t>(slot));
        }
        wardrobe.wear({Nose, Cap, Tee, Bermudas, Sneakers});
    }

    void sellRaceClothes() {
        sellForRaces(Jersey, ClothesSlot::TShirts, tucked);
        sellForRaces(Leathers, ClothesSlot::Trousers, FakeWardrobe::usualStyle);
        sellForRaces(RaceBoots, ClothesSlot::Boots, FakeWardrobe::usualStyle);
    }

    static constexpr uint32_t tucked = 6;

    Town town;

  private:
    static constexpr uint32_t race = 700;
    static constexpr uint32_t underRace = 701;

    void sellForRaces(uint32_t id, ClothesSlot slot, uint32_t style) {
        constexpr uint32_t shortSleeves = 0xd0e9dcbf;
        town.wardrobe.sell(id, slot, FakeWardrobe::men);
        town.wardrobe.setStylesOf(id, {shortSleeves, style});
        town.wardrobe.setKindOfStyle(id, style, underRace);
    }
};

} // namespace

TEST(dressesSomebodyInWhatGoesWithANewPiece) {
    test::start();
    RaceTown shops;
    shops.sellRaceClothes();
    CHECK(clothes().putOn(pieceOf(Protector)));
    test::frame();
    CHECK(shops.town.wardrobe.worn() ==
          Ids({Cap, Nose, Protector, RaceTown::Jersey, RaceTown::Leathers, RaceTown::RaceBoots}));
    CHECK_EQUAL(shops.town.wardrobe.styleOf(RaceTown::Jersey), RaceTown::tucked);
    CHECK(clothes().isDressed());

    /* And the other way round. */
    CHECK(clothes().putOn(pieceOf(Tee)));
    test::frame();
    CHECK(shops.town.wardrobe.worn() == Ids({Cap, Tee, Nose, RaceTown::Leathers, RaceTown::RaceBoots}));
}

TEST(keepsTheRestOnUnderAPieceThatGoesWithIt) {
    test::start();
    const RaceTown shops;
    CHECK(clothes().putOn(pieceOf(RaceTown::Vest)));
    test::frame();
    CHECK(shops.town.wardrobe.worn() == Ids({Cap, Tee, Nose, RaceTown::Vest, RaceTown::Bermudas, RaceTown::Sneakers}));
}

TEST(changesNothingWhenNothingGoesWithANewPiece) {
    test::start();
    const RaceTown shops;
    CHECK(!clothes().putOn(pieceOf(Protector)));
    test::frame();
    CHECK(shops.town.wardrobe.worn() == Ids({Cap, Tee, Nose, RaceTown::Bermudas, RaceTown::Sneakers}));
    CHECK_EQUAL(shops.town.wardrobe.drafts, 0);
}

TEST(wearsTheOldPieceInAnotherWayThatGoesWithTheNewOne) {
    constexpr uint32_t loose = 5;
    constexpr uint32_t buttoned = 6;
    constexpr uint32_t looseKind = 710;
    test::start();
    Town town;
    town.wardrobe.setStylesOf(Shirt, {FakeWardrobe::usualStyle, loose, buttoned});
    town.wardrobe.setKindOfStyle(Shirt, FakeWardrobe::usualStyle, looseKind);
    town.wardrobe.setKindOfStyle(Shirt, loose, looseKind);
    town.wardrobe.setClash(looseKind, static_cast<uint32_t>(ClothesSlot::Trousers));
    town.wardrobe.sell(RaceTown::Bermudas, ClothesSlot::Shorts, FakeWardrobe::men);
    town.wardrobe.wear({Nose, Shirt, RaceTown::Bermudas});
    const ClothesSlot shorts = ClothesSlot::Shorts;
    const ClothesPiece chinos = pieceOf(Chinos);
    CHECK(clothes().change({&chinos, 1}, {&shorts, 1}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Chinos, Nose, Shirt}));
    CHECK_EQUAL(town.wardrobe.styleOf(Shirt), buttoned);

    /* The new piece is the one that adapts when it can. */
    town.wardrobe.wear({Nose, Tee, Chinos});
    CHECK(clothes().putOn(pieceOf(Shirt)));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Nose, Shirt}));
    CHECK_EQUAL(town.wardrobe.styleOf(Shirt), buttoned);
}

TEST(refusesAnAccessoryThatWouldTakeClothesOff) {
    constexpr uint32_t bodyChain = 100;
    test::start();
    Town town;
    town.wardrobe.sell(bodyChain, ClothesSlot::Necklaces, FakeWardrobe::men);
    CHECK(clothes().putOn(pieceOf(bodyChain)));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Nose, bodyChain}));

    town.wardrobe.wear({Cap, Tee, Chinos, Nose});
    town.wardrobe.setClash(static_cast<uint32_t>(ClothesSlot::Necklaces), static_cast<uint32_t>(ClothesSlot::Trousers));
    CHECK(!clothes().putOn(pieceOf(bodyChain)));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Nose}));
}

TEST(leavesTheRestToTheGameWhenNobodyHasToStayDressed) {
    test::start();
    RaceTown shops;
    shops.sellRaceClothes();
    CHECK(clothes().putOn(pieceOf(Protector), false));
    test::frame();
    CHECK(shops.town.wardrobe.worn() == Ids({Cap, Nose, Protector}));
}

TEST(aBaseLayerCoversTheBody) {
    constexpr uint32_t longSleeves = 100;
    test::start();
    Town town;
    town.wardrobe.sell(longSleeves, ClothesSlot::BaseTops, FakeWardrobe::women);
    town.wardrobe.setClash(static_cast<uint32_t>(ClothesSlot::BaseTops), static_cast<uint32_t>(ClothesSlot::TShirts));
    town.wardrobe.wear({Nose, Blouse, Jeans});
    CHECK(clothes().putOn(pieceOf(longSleeves)));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Jeans, Nose, longSleeves}));
    CHECK(clothes().isDressed());
}

TEST(saysWhenTheGameRefusesClothes) {
    test::start();
    Town town;
    CHECK(!clothes().putOn({.id = 12345, .slot = ClothesSlot::Hats}));
    CHECK_EQUAL(town.wardrobe.drafts, 0);
    town.wardrobe.hasRoom = false;
    CHECK(!clothes().putOn({.id = Beret, .slot = ClothesSlot::Hats}));
    test::frames(2);
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Nose}));
}

TEST(leavesOutWhatTheGameRefuses) {
    test::start();
    const Town town;
    const ClothesPiece outfit[] = {
        {.id = 12345, .slot = ClothesSlot::Shirts},
        {.id = Beret, .slot = ClothesSlot::Hats},
    };
    CHECK(clothes().change(outfit, {}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Beret, Tee, Chinos, Nose}));
}

TEST(aRefusedPieceLeavesTheOldOneOn) {
    test::start();
    Town town;
    const ClothesPiece outfit[] = {
        {.id = 12345, .slot = ClothesSlot::TShirts},
        {.id = Beret, .slot = ClothesSlot::Hats},
    };
    CHECK(clothes().change(outfit, {}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Beret, Tee, Chinos, Nose}));

    /* A dress would have taken the place of the top and the trousers. */
    const ClothesPiece evening[] = {
        {.id = 12345, .slot = ClothesSlot::Dresses},
        {.id = Cap, .slot = ClothesSlot::Hats},
        {.id = Shirt, .slot = ClothesSlot::Shirts},
    };
    CHECK(clothes().change(evening, {}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Nose, Shirt}));
}

TEST(changesNothingThatWouldLeaveSomebodyUndressed) {
    test::start();
    Town town;
    constexpr uint32_t tunic = 90;
    constexpr uint32_t vest = 91;
    town.wardrobe.add(tunic, ClothesSlot::Dresses); /* nothing tells whom they are for */
    town.wardrobe.add(vest, ClothesSlot::TankTops);
    town.wardrobe.wear({Nose, tunic});
    CHECK(clothes().madeFor() == MadeFor::Anyone);
    CHECK(clothes().isDressed());
    CHECK(!clothes().putOn({.id = vest, .slot = ClothesSlot::TankTops}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Nose, tunic}));
    CHECK_EQUAL(town.wardrobe.drafts, 0);
}

TEST(tellsGarmentsFromPartsOfTheBody) {
    test::start();
    Town town;
    constexpr uint32_t onlyForOthers = 0x7001;
    town.wardrobe.add(onlyForOthers, ClothesSlot::Hats);
    CHECK(isGarment(pieceOf(Chinos)));
    CHECK(isGarment(pieceOf(onlyForOthers)));
    CHECK(!isGarment(pieceOf(Nose)));
}

TEST(knowsWhoIsDressed) {
    test::start();
    Town town;
    CHECK(clothes().isDressed());
    town.wardrobe.wear({Nose, Chinos});
    CHECK(clothes().isDressed()); /* a man on the beach */
    town.wardrobe.wear({Nose, Tee});
    CHECK(!clothes().isDressed());
    town.wardrobe.wear({Nose, Jeans});
    CHECK(!clothes().isDressed());
    town.wardrobe.wear({Gown});
    CHECK(clothes().isDressed());
}

TEST(theOutfitOfThePlayerStaysLoadedInACrowd) {
    constexpr int32_t crowd = 70;
    using Entities = test::FakeEntities<crowd>;
    test::start();
    Town town;
    town.wardrobe.wearOutfit({Cap, Tee, Chinos, Nose}, {});
    Player::current().wearEdited({.id = 1, .variant = 1});
    Entities::use(EntityKind::Person);
    for (int32_t i = 0; i < crowd; i++) {
        Entities::set(i, 0, uint32_t{1});
        Person(Entities::handle(i)).wearEdited({.id = 1, .variant = 1});
    }
    CHECK_EQUAL(town.wardrobe.loads, 64);
    test::put(addresses::entityObject, fake::entityObject); /* only the player is left */
    test::frame();
    CHECK_EQUAL(town.wardrobe.loads, 1);
}

TEST(knowsThePiecesOfTheFirstOutfitAfterEveryChange) {
    test::start();
    Town town;
    town.wardrobe.wearOutfit({Cap, Tee, Chinos, Nose}, {Cap, Nose});
    CHECK(clothes().strip());
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Nose}));

    const ClothesPiece own[] = {
        {.id = Cap, .slot = ClothesSlot::Hats},
        {.id = Tee, .slot = ClothesSlot::TShirts},
        {.id = Chinos, .slot = ClothesSlot::Trousers},
    };
    CHECK(clothes().change(own, {}));
    test::frame();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Nose}));
    CHECK_EQUAL(town.wardrobe.loads, 1);

    /* Another outfit of the game does not need the first one. */
    Player::current().wear({.id = 1, .variant = 2});
    CHECK_EQUAL(town.wardrobe.loads, 0);
}

TEST(keepsNoOutfitForSomebodyWhoIsGone) {
    test::start();
    Town town;
    town.wardrobe.wearOutfit({Cap, Tee, Chinos, Nose}, {});
    CHECK(clothes().takeOff(ClothesSlot::Hats));
    test::frame();
    CHECK_EQUAL(town.wardrobe.loads, 1);
    test::put(addresses::entityObject, +[](const Handle * /*entity*/) { return uintptr_t{0}; });
    test::frame();
    CHECK_EQUAL(town.wardrobe.loads, 0);
}

/* Body armour that shops have, and a protector that stops no bullets. */
class ArmourTown {
  public:
    ArmourTown() {
        for (const PieceId piece : {Protector, Plates, Harness}) {
            town.wardrobe.sell(piece, ClothesSlot::BodyArmour, FakeWardrobe::men);
        }
        town.wardrobe.sell(Corselet, ClothesSlot::BodyArmour, FakeWardrobe::women);
        for (const PieceId piece : {Plates, Corselet, Harness}) {
            town.wardrobe.setTagsOf(piece, {FakeOwnArmour::bodyArmourTag});
        }
    }

    Town town;
};

TEST(findsTheBodyArmourOfACharacter) {
    test::start();
    const ArmourTown shops;
    FakeOwnArmour owned(FakeOwnArmour::man);
    const OwnArmour armour(Player::current());
    CHECK(!armour.piece());

    owned.add(Cap, 1);
    owned.add(Harness, 1);
    owned.add(Protector);
    owned.add(Corselet);
    CHECK(!armour.piece());
    owned.add(Plates);
    owned.add(Harness);
    CHECK_EQUAL(armour.piece().id, uint32_t{Plates});
}

TEST(findsTheBodyArmourOfWhoWearsNothing) {
    test::start();
    ArmourTown shops;
    shops.town.wardrobe.wear({});
    FakeOwnArmour owned(FakeOwnArmour::man);
    owned.add(Corselet);
    owned.add(Plates);
    CHECK_EQUAL(OwnArmour(Player::current()).piece().id, uint32_t{Plates});
}

TEST(givesBodyArmourThatFitsTheCharacter) {
    test::start();
    const ArmourTown shops;
    const FakeOwnArmour owned(FakeOwnArmour::man);
    const OwnArmour armour(Player::current());
    CHECK(!armour.give(pieceOf(Corselet)));
    CHECK(!armour.give({}));
    CHECK(armour.give(pieceOf(Plates)));
    CHECK(owned.pieces() == Ids({Plates}));
    CHECK_EQUAL(armour.piece().id, uint32_t{Plates});
}

TEST(tellsTheGameWhichBodyArmourIsWorn) {
    test::start();
    const ArmourTown shops;
    FakeOwnArmour owned(FakeOwnArmour::man);
    owned.add(Plates);
    const OwnArmour armour(Player::current());
    CHECK(!armour.markWorn({}));
    CHECK(!armour.markWorn(pieceOf(Harness)));
    CHECK(owned.worn().empty());
    CHECK(armour.markWorn(pieceOf(Plates)));
    CHECK(owned.worn() == Ids({Plates}));
}

TEST(hasNoBodyArmourWithoutAnInventory) {
    test::start();
    const ArmourTown shops;
    const FakeOwnArmour owned(FakeOwnArmour::man);
    test::put(addresses::inventoryOf, +[](uint32_t) { return uintptr_t{0}; });
    const OwnArmour armour(Player::current());
    CHECK(!armour.piece());
    CHECK(!armour.give(pieceOf(Plates)));
    CHECK(!armour.markWorn(pieceOf(Plates)));
}
