#include "check.hpp"
#include "fake_keyboard.hpp"
#include "fake_own_armour.hpp"
#include "fake_wardrobe.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "self/wardrobe.hpp"
#include "settings/settings.hpp"

#include "core/preview.hpp"
#include "core/shortcuts.hpp"

#include <algorithm>
#include <cstring>

/* The Wardrobe Menu, for a man in a town with few shops. */

using namespace ol;
using test::FakeOwnArmour;
using test::FakeWardrobe;

namespace {

enum PieceId : uint32_t {
    Cap = 10,
    Beret = 11,
    Tee = 20,
    Vest = 21,
    Chinos = 30,
    Shorts = 31,
    Sneakers = 40,
    Goatee = 50,
    Beard = 51,
    Rose = 60,
    Gown = 70
};

using Ids = std::vector<uint32_t>;

class Town {
  public:
    Town() {
        wardrobe.sell(Cap, ClothesSlot::Hats, FakeWardrobe::men);
        wardrobe.sell(Beret, ClothesSlot::Hats, FakeWardrobe::men);
        wardrobe.sell(Tee, ClothesSlot::TShirts, FakeWardrobe::men);
        wardrobe.sell(Vest, ClothesSlot::TankTops, FakeWardrobe::men);
        wardrobe.sell(Chinos, ClothesSlot::Trousers, FakeWardrobe::men);
        wardrobe.sell(Shorts, ClothesSlot::Shorts, FakeWardrobe::men);
        wardrobe.sell(Sneakers, ClothesSlot::Shoes, FakeWardrobe::men);
        wardrobe.sell(Rose, ClothesSlot{textKeyOf("tattoolegkneelt")}, 0, FakeWardrobe::body, FakeWardrobe::tattoo);
        wardrobe.sell(Gown, ClothesSlot::Dresses, FakeWardrobe::women);
        wardrobe.add(Goatee, ClothesSlot::Beard);
        wardrobe.add(Beard, ClothesSlot::Beard);
        wardrobe.name(Cap, "Baseball cap", "Black");
        wardrobe.name(Beret, "Baseball cap", "White");
        wardrobe.name(Tee, "Plain tee", "Red");
        wardrobe.name(Rose, "Outline", "Rose");
        wardrobe.wear({Cap, Tee, Chinos, Sneakers});
        test::openMenu();
        rows::choose("Clothes & looks");
        rows::choose("Clothes & looks");
    }

    FakeWardrobe wardrobe;
};

/* Only who wears body armour has room for some. The shops list another one before the one that the game gives. */
struct ArmouredTown {
    static constexpr uint32_t olive = 0x3fc7fc1;
    static constexpr uint32_t blackForMen = textKeyOf("garment_s01_armortorsomilitary_mr1_000_001");
    static constexpr uint32_t blackForWomen = textKeyOf("garment_s01_armortorsomilitary_fr1_000_001");
    static constexpr uint32_t khaki = 0xcf6b169f;

    explicit ArmouredTown(uint32_t wearer = FakeWardrobe::men) {
        wardrobe.sell(Tee, ClothesSlot::TShirts, wearer);
        wardrobe.sell(Chinos, ClothesSlot::Trousers, wearer);
        sellArmour(olive, wearer);
        sellArmour(khaki, wearer);
        sellArmour(blackForMen, FakeWardrobe::men);
        sellArmour(blackForWomen, FakeWardrobe::women);
        wardrobe.wear({Tee, Chinos});
        worn = &wardrobe;
        filled = 0;
        test::put(
            natives::pedMaxArmour, +[](NativeContext *context) {
                const bool hasArmour = static_cast<bool>(armourOn(*worn));
                context->result[0].u = hasArmour ? 0x42480000 : 0; /* 50.0 */
            });
        test::put(natives::pedSetArmour, +[](NativeContext * /*context*/) { filled++; });
        test::openMenu();
        rows::choose("Player");
    }

    void sellArmour(uint32_t piece, uint32_t wearer) {
        wardrobe.sell(piece, ClothesSlot::BodyArmour, wearer);
        wardrobe.setTagsOf(piece, {FakeOwnArmour::bodyArmourTag});
    }

    /* Or 0. */
    static uint32_t armourOn(const FakeWardrobe &wardrobe) {
        for (const uint32_t piece : wardrobe.worn()) {
            if (piece == olive || piece == khaki || piece == blackForMen || piece == blackForWomen) {
                return piece;
            }
        }
        return 0;
    }

    [[nodiscard]] uint32_t armour() const { return armourOn(wardrobe); }

    FakeWardrobe wardrobe;
    static inline const FakeWardrobe *worn = nullptr;
    static inline int32_t filled = 0;
};

/* A woman, in a town that has a scarf for her, and a tie on a man in the street. */
struct TownWithScarf {
    static constexpr uint32_t blouse = 80;
    static constexpr uint32_t slacks = 81;
    static constexpr uint32_t scarf = 0xebdc77de;
    static constexpr uint32_t tieOfAMan = 0xda2d668c;

    explicit TownWithScarf(uint32_t wearer = FakeWardrobe::women, bool hasScarf = true) {
        wardrobe.sell(blouse, ClothesSlot::Shirts, wearer);
        wardrobe.sell(slacks, ClothesSlot::Trousers, wearer);
        wardrobe.add(tieOfAMan, ClothesSlot::Neckwear);
        if (hasScarf) {
            wardrobe.add(scarf, ClothesSlot::Neckwear);
        }
        wardrobe.wear({blouse, slacks});
        test::openMenu();
        rows::choose("Clothes & looks");
        rows::choose("Clothes & looks");
    }

    FakeWardrobe wardrobe;
};

/* A man in a shirt. Two people whom he never meets have a tie each. */
struct TownWithLenders {
    static constexpr uint32_t shirt = 80;
    static constexpr uint32_t slacks = 81;
    static constexpr uint32_t jacket = 82;
    static constexpr uint32_t dark = 0xc2919766;    /* Navy, checked */
    static constexpr uint32_t striped = 0xa062151c; /* Tie 8 */

    static constexpr uint64_t manager = hashOf("a_m_m_aa_corporate_formal_mixed_high_00");
    static constexpr uint32_t usual = FakeWardrobe::usualStyle;
    static constexpr uint32_t overShirt = 0xd9f54b42;
    static constexpr uint32_t underJacket = 0xa5366f0e;
    static constexpr uint32_t closedJacket = 0x668eb5c3;

    explicit TownWithLenders(uint32_t wearer = FakeWardrobe::men) {
        wardrobe.sell(shirt, ClothesSlot::Shirts, wearer);
        wardrobe.sell(slacks, ClothesSlot::Trousers, wearer);
        wardrobe.sell(jacket, ClothesSlot::Jackets, wearer);
        wardrobe.name(jacket, "Suit jacket", "Black");
        wardrobe.lend(dark, ClothesSlot::Neckwear, manager, textKeyOf("outfit_16"));
        wardrobe.lend(striped, ClothesSlot::Neckwear, manager, textKeyOf("outfit_25"));
        wardrobe.wear(plain);
        become(1);
        openWardrobe();
    }

    ~TownWithLenders() { become(0); }
    TownWithLenders(const TownWithLenders &) = delete;
    TownWithLenders &operator=(const TownWithLenders &) = delete;

    static void openWardrobe() {
        test::openMenu();
        rows::choose("Clothes & looks");
        rows::choose("Clothes & looks");
    }

    static void become(uint64_t model) {
        constexpr size_t archetypeField = 0x20;
        constexpr size_t modelField = 0x60;
        alignas(8) static uint8_t archetype[0x80];
        static const void *const type = archetype;
        std::memcpy(&archetype[modelField], &model, sizeof model);
        std::memcpy(fake::playerObject + archetypeField, &type, sizeof type);
        test::put(values::entityArchetype, archetypeField);
        test::put(values::archetypeModel, modelField);
    }

    /* From the page of the wardrobe. */
    static void pickFirstTie() {
        rows::choose("Accessories");
        CHECK(rows::select("Tie"));
        test::press(buttons::padRight);
    }

    /* Long enough for all that is not needed any more to go back. */
    static void settle() { test::frames(100); }

    FakeWardrobe wardrobe;
    const Ids plain = {shirt, slacks};
    const Ids withDark = {shirt, slacks, dark};
};

/* The game needs a moment for each change. */
void waitForChange() {
    test::frames(3);
}

} // namespace

TEST(refillsArmourAndPutsSomeOnFirst) {
    test::start();
    const ArmouredTown town;
    FakeOwnArmour owned(FakeOwnArmour::man);
    owned.add(ArmouredTown::khaki);
    rows::choose("Refill armour");
    CHECK_EQUAL(ArmouredTown::filled, 0);
    test::frames(40);
    CHECK_EQUAL(town.armour(), ArmouredTown::khaki);
    CHECK_EQUAL(ArmouredTown::filled, 6);
    CHECK(owned.worn() == Ids({ArmouredTown::khaki}));

    rows::choose("Refill armour");
    CHECK_EQUAL(ArmouredTown::filled, 12);
    test::frames(400);
    CHECK_EQUAL(ArmouredTown::filled, 12);
    CHECK_EQUAL(town.wardrobe.drafts, 0);
    CHECK(owned.pieces() == Ids({ArmouredTown::khaki}));
}

TEST(givesArmourToWhoOwnsNone) {
    test::start();
    const ArmouredTown town(FakeWardrobe::women);
    const FakeOwnArmour owned(FakeOwnArmour::woman);
    rows::choose("Refill armour");
    test::frames(40);
    CHECK_EQUAL(town.armour(), ArmouredTown::blackForWomen);
    CHECK(owned.pieces() == Ids({ArmouredTown::blackForWomen}));
    CHECK(owned.worn() == Ids({ArmouredTown::blackForWomen}));
}

/* A woman who wears the clothes of a man. */
TEST(givesNoArmourThatIsNotMadeForTheCharacter) {
    test::start();
    const ArmouredTown town;
    FakeOwnArmour owned(FakeOwnArmour::woman);
    owned.add(ArmouredTown::blackForWomen);
    rows::choose("Refill armour");
    test::frames(40);
    CHECK_EQUAL(town.armour(), ArmouredTown::blackForMen);
    CHECK_EQUAL(ArmouredTown::filled, 6);
    CHECK(owned.pieces() == Ids({ArmouredTown::blackForWomen}));
    CHECK(owned.worn().empty());
}

TEST(refillsOtherArmourWithoutChangingIt) {
    test::start();
    ArmouredTown town;
    FakeOwnArmour owned(FakeOwnArmour::man);
    owned.add(ArmouredTown::blackForMen);
    town.wardrobe.wear({Tee, Chinos, ArmouredTown::olive});
    rows::choose("Refill armour");
    test::frames(40);
    CHECK_EQUAL(town.armour(), ArmouredTown::olive);
    CHECK_EQUAL(ArmouredTown::filled, 6);
    CHECK(owned.worn().empty());
}

TEST(refillingTellsTheGameThatOwnArmourIsWorn) {
    test::start();
    ArmouredTown town;
    FakeOwnArmour owned(FakeOwnArmour::man);
    owned.add(ArmouredTown::blackForMen);
    town.wardrobe.wear({Tee, Chinos, ArmouredTown::blackForMen});
    rows::choose("Refill armour");
    CHECK(owned.worn() == Ids({ArmouredTown::blackForMen}));
}

TEST(picksTheColourOfAHatInPlace) {
    test::start();
    const Town town;
    rows::choose("Hats, masks & glasses");
    rows::choose("Hats");
    CHECK(test::shows("Black"));
    CHECK(rows::select("Baseball cap"));
    test::press(buttons::padRight);
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Beret, Tee, Chinos, Sneakers}));
    CHECK_EQUAL(test::game.message, "White");
    rows::choose("None");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Sneakers}));

    /* Now it only shows the colour, until Cross puts it on. */
    CHECK(rows::select("Baseball cap"));
    test::press(buttons::padRight);
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Sneakers}));
    test::press(buttons::cross);
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
}

TEST(showsAPictureOfTheChosenColour) {
    test::start();
    Town town;
    town.wardrobe.addPicture(Beret, 0x77);
    rows::choose("Hats, masks & glasses");
    rows::choose("Hats");
    CHECK(!isPreviewVisible()); /* None */
    rows::select("Baseball cap");
    CHECK(!isPreviewVisible()); /* the black one */
    test::press(buttons::padRight);
    CHECK(isPreviewVisible());
    fake::loadedTextures.insert(0x77);
    test::frame();
    CHECK_EQUAL(fake::drawTextureCalls.back().args[1].u, 0x77U);
}

TEST(offersNoDressesToMen) {
    test::start();
    const Town town;
    rows::choose("Bottoms & dresses");
    CHECK(test::shows("Trousers"));
    CHECK(!test::shows("Dresses"));
}

TEST(slidesThroughBeards) {
    test::start();
    const Town town;
    rows::choose("Hair & beard");
    CHECK(rows::select("Beard"));
    test::press(buttons::padRight);
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers, Goatee}));
    test::press(buttons::padRight);
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers, Beard}));
}

TEST(addsAndRemovesTattoos) {
    test::start();
    const Town town;
    rows::choose("Tattoos");
    rows::choose("Left leg");
    rows::choose("Rose");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers, Rose}));
    test::press(buttons::circle);
    rows::choose("Remove all tattoos");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
}

TEST(aSecondPressTakesItOff) {
    test::start();
    const Town town;
    rows::choose("Tattoos");
    rows::choose("Left leg");
    rows::choose("Rose");
    waitForChange();
    rows::choose("Rose");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
    rows::choose("Rose");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers, Rose}));

    test::press(buttons::circle);
    test::press(buttons::circle);
    rows::choose("Hats, masks & glasses");
    rows::choose("Hats");
    CHECK(rows::choose("Baseball cap"));
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Sneakers, Rose}));
}

TEST(aSecondPressKeepsTheTrousersOn) {
    test::start();
    Town town;
    town.wardrobe.name(Chinos, "Chinos", "Beige");
    rows::choose("Bottoms & dresses");
    rows::choose("Trousers");
    CHECK(rows::choose("Chinos"));
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
}

TEST(takesThingsOff) {
    test::start();
    const Town town;
    rows::choose("Take off");
    CHECK(test::shows("Baseball cap"));
    rows::choose("Baseball cap");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Sneakers}));
    test::press(buttons::circle);
    rows::choose("Undo last change");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
}

/* Moves from the last row to the first outfit, and does what Left and Right lead to. */
static void useAct(uint32_t direction, int32_t presses) {
    CHECK(rows::select("Save the outfit I have now"));
    test::press(buttons::padUp);
    for (int32_t i = 0; i < presses; i++) {
        test::press(direction);
    }
    test::press(buttons::cross);
}

TEST(savesAnOutfit) {
    test::start();
    Town town;
    rows::choose("Save the outfit I have now");
    test::frame();
    CHECK(test::shows("Outfit 1 (for men, 4 pieces)"));
    town.wardrobe.wear({Vest, Shorts, Sneakers});
    CHECK(rows::choose("Outfit 1 (for men, 4 pieces)"));
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
}

TEST(putsAScarfOnAndTakesItOff) {
    test::start();
    using Town = TownWithScarf;
    const Town town;
    rows::choose("Accessories");
    rows::choose("Red scarf");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Town::blouse, Town::slacks, Town::scarf}));
    rows::choose("Red scarf");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Town::blouse, Town::slacks}));
}

TEST(savesAScarfWithAnOutfit) {
    test::start();
    using Town = TownWithScarf;
    Town town;
    town.wardrobe.wear({Town::blouse, Town::slacks, Town::scarf});
    rows::choose("Save the outfit I have now");
    test::frame();
    CHECK(test::shows("Outfit 1 (for women, 3 pieces)"));
    town.wardrobe.wear({Town::blouse, Town::slacks});
    CHECK(rows::choose("Outfit 1 (for women, 3 pieces)"));
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Town::blouse, Town::slacks, Town::scarf}));
}

TEST(offersAScarfOnlyWhereItFits) {
    test::start();
    {
        const TownWithScarf town(FakeWardrobe::men);
        rows::choose("Accessories");
        CHECK(test::shows("Watches"));
        CHECK(!test::shows("From an outfit of the story"));
    }
    test::start();
    const TownWithScarf town(FakeWardrobe::women, false);
    rows::choose("Accessories");
    CHECK(test::shows("Watches"));
    CHECK(!test::shows("Red scarf"));
}

TEST(takesOffTheScarfOfAStoryOutfit) {
    test::start();
    using Town = TownWithScarf;
    constexpr uint32_t storyShirt = 82; /* no shop has it, so nothing tells who it is for */
    Town town;
    town.wardrobe.add(storyShirt, ClothesSlot::Shirts);
    town.wardrobe.wear({storyShirt, Town::scarf});
    rows::choose("Accessories");
    rows::choose("Red scarf");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({storyShirt}));
}

TEST(borrowsATieForAsLongAsItIsWorn) {
    test::start();
    using Town = TownWithLenders;
    const Town town;
    Town::pickFirstTie();
    waitForChange();
    CHECK(test::shows(">Navy, checked<"));
    CHECK(town.wardrobe.worn() == town.withDark);
    CHECK_EQUAL(town.wardrobe.styleOf(Town::dark), Town::overShirt);
    test::frames(1000);
    CHECK(town.wardrobe.worn() == town.withDark);
    CHECK_EQUAL(town.wardrobe.lent(), 1);

    test::press(buttons::padLeft);
    waitForChange();
    CHECK(town.wardrobe.worn() == town.plain);
    Town::settle();
    CHECK_EQUAL(town.wardrobe.lent(), 0);
    CHECK_EQUAL(town.wardrobe.drafts, 0);
}

TEST(waitsForTheLenderOfATie) {
    test::start();
    using Town = TownWithLenders;
    Town town;
    town.wardrobe.canLend = false;
    Town::pickFirstTie();
    test::frames(100);
    CHECK(town.wardrobe.worn() == town.plain);
    town.wardrobe.canLend = true;
    waitForChange();
    CHECK(town.wardrobe.worn() == town.withDark);
}

TEST(leavesTheClothesAloneWithoutALender) {
    test::start();
    using Town = TownWithLenders;
    Town town;
    town.wardrobe.canLend = false;
    Town::pickFirstTie();
    test::frames(310);
    CHECK_EQUAL(test::game.message, "It did not load. Try again.");
    CHECK(town.wardrobe.worn() == town.plain);
    CHECK_EQUAL(town.wardrobe.lent(), 0);
    Town::settle();
    CHECK(test::shows(">None<"));

    /* The game may lack one. */
    test::press(buttons::padRight);
    waitForChange();
    test::press(buttons::padRight);
    waitForChange();
    CHECK_EQUAL(test::game.message, "The game does not have this one.");
    CHECK(town.wardrobe.worn() == town.plain);
    Town::settle();
    CHECK(test::shows(">None<"));
    CHECK_EQUAL(town.wardrobe.lent(), 0);
}

TEST(changesFromOneTieToAnother) {
    test::start();
    using Town = TownWithLenders;
    const Town town;
    Town::pickFirstTie();
    waitForChange();
    for (int32_t i = 0; i < 7; i++) {
        test::press(buttons::padRight);
    }
    waitForChange();
    CHECK(test::shows(">Navy 1<"));
    CHECK(town.wardrobe.worn() == Ids({Town::shirt, Town::slacks, Town::striped}));
    CHECK_EQUAL(town.wardrobe.styleOf(Town::striped), Town::usual);
    Town::settle();
    CHECK_EQUAL(town.wardrobe.lent(), 1);
}

TEST(wearsATieUnderAJacket) {
    test::start();
    using Town = TownWithLenders;
    Town town;
    town.wardrobe.sell(Tee, ClothesSlot::TShirts, FakeWardrobe::men);
    town.wardrobe.wear({Town::shirt, Town::slacks, Town::jacket});
    town.wardrobe.restyle(Town::jacket, Town::closedJacket);
    Town::pickFirstTie();
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Town::shirt, Town::slacks, Town::jacket, Town::dark}));
    CHECK_EQUAL(town.wardrobe.styleOf(Town::dark), Town::underJacket);

    test::press(buttons::circle);
    rows::choose("Tops");
    rows::choose("Jackets");
    rows::choose("None");
    waitForChange();
    CHECK(town.wardrobe.worn() == town.withDark);
    CHECK_EQUAL(town.wardrobe.styleOf(Town::dark), Town::overShirt);

    /* A jacket from the shops is worn in the usual way, over a T-shirt. */
    CHECK(rows::choose("Suit jacket"));
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Tee, Town::slacks, Town::jacket, Town::dark}));
    CHECK_EQUAL(town.wardrobe.styleOf(Town::jacket), Town::usual);
    CHECK_EQUAL(town.wardrobe.styleOf(Town::dark), Town::usual);
}

TEST(keepsATieInASavedOutfitAfterARestart) {
    test::start();
    using Town = TownWithLenders;
    Town town;
    Town::pickFirstTie();
    waitForChange();
    test::press(buttons::circle);
    rows::choose("Save the outfit I have now");
    test::frame();
    CHECK(test::shows("Outfit 1 (for men, 3 pieces)"));
    town.wardrobe.wear(town.plain);
    Town::settle();
    CHECK_EQUAL(town.wardrobe.lent(), 0);
    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    CHECK(saved.find("outfit0=") != std::string::npos);

    test::start(saved.c_str());
    const Town later;
    CHECK(rows::choose("Outfit 1 (for men, 3 pieces)"));
    waitForChange();
    CHECK(later.wardrobe.worn() == later.withDark);
    CHECK_EQUAL(later.wardrobe.styleOf(Town::dark), Town::overShirt);
    CHECK_EQUAL(later.wardrobe.lent(), 1);
}

TEST(aSavedOutfitWaitsAsAWhole) {
    test::start();
    using Town = TownWithLenders;
    Town town;
    Town::pickFirstTie();
    waitForChange();
    test::press(buttons::circle);
    rows::choose("Save the outfit I have now");
    const Ids other = {Town::slacks, Town::jacket};
    town.wardrobe.wear(other);
    Town::settle();
    town.wardrobe.canLend = false;
    CHECK(rows::choose("Outfit 1 (for men, 3 pieces)"));
    test::frames(100);
    CHECK(town.wardrobe.worn() == other);
    test::frames(210);
    CHECK_EQUAL(test::game.message, "It did not load. Try again.");
    CHECK(town.wardrobe.worn() == other);
    CHECK_EQUAL(town.wardrobe.lent(), 0);
}

TEST(bringsATieBackWithUndo) {
    test::start();
    using Town = TownWithLenders;
    const Town town;
    Town::pickFirstTie();
    waitForChange();
    test::press(buttons::padLeft);
    Town::settle();
    CHECK_EQUAL(town.wardrobe.lent(), 0);
    test::press(buttons::circle);
    rows::choose("Undo last change");
    waitForChange();
    CHECK(town.wardrobe.worn() == town.withDark);
    CHECK_EQUAL(town.wardrobe.lent(), 1);
}

TEST(undoesNothingForSomebodyElse) {
    test::start();
    const Town town;
    CHECK(rows::choose("Hats, masks & glasses"));
    CHECK(rows::choose("Hats"));
    CHECK(rows::choose("None"));
    waitForChange();
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::put(natives::playerHandle, +[](NativeContext *context) { context->result[0].u = 1; });
    test::put(
        addresses::entityObject,
        +[](const Handle * /*entity*/) { return reinterpret_cast<uintptr_t>(fake::playerObject); });
    CHECK(rows::choose("Undo last change"));
    CHECK_EQUAL(test::game.message, "There is nothing to undo.");
}

TEST(locksAnOutfitWithATie) {
    test::start();
    using Town = TownWithLenders;
    Town town;
    Town::pickFirstTie();
    waitForChange();
    test::press(buttons::circle);
    rows::choose("Lock outfit");
    test::frames(120);
    town.wardrobe.wear(town.plain);
    town.wardrobe.canLend = false; /* a slow one */
    test::frames(200);
    town.wardrobe.canLend = true;
    test::frames(120);
    CHECK(town.wardrobe.worn() == town.withDark);
    CHECK_EQUAL(town.wardrobe.lent(), 1);

    /* The lock does not bring back what the user takes off. */
    rows::choose("Accessories");
    CHECK(rows::select("Tie"));
    test::press(buttons::padLeft);
    test::frames(300);
    CHECK(town.wardrobe.worn() == town.plain);
    CHECK_EQUAL(town.wardrobe.lent(), 0);
    test::press(buttons::circle);
    rows::choose("Lock outfit");
}

TEST(leavesNoTieBehindForSomebodyElse) {
    test::start();
    using Town = TownWithLenders;
    Town town;
    town.wardrobe.canLend = false;
    Town::pickFirstTie();
    waitForChange();
    Town::become(2);
    town.wardrobe.canLend = true;
    waitForChange();
    CHECK(town.wardrobe.worn() == town.plain);
    Town::settle();
    CHECK_EQUAL(town.wardrobe.lent(), 0);

    /* An outfit of the story takes the place of one with a tie. */
    test::press(buttons::padRight);
    waitForChange();
    CHECK(town.wardrobe.worn() == town.withDark);
    town.wardrobe.wear({Town::slacks, Town::jacket});
    Town::settle();
    CHECK(test::shows(">None<"));
    CHECK_EQUAL(town.wardrobe.lent(), 0);
}

TEST(dropsATieThatIsStillLoadingForNewClothes) {
    test::start();
    using Town = TownWithLenders;
    Town town;
    town.wardrobe.canLend = false;
    Town::pickFirstTie();
    waitForChange();
    allowNewOutfit(); /* as the page for the models does */
    town.wardrobe.canLend = true;
    Town::settle();
    CHECK(town.wardrobe.worn() == town.plain);
    CHECK_EQUAL(town.wardrobe.lent(), 0);
}

TEST(disablingAllModsTakesALentTieOff) {
    test::start();
    using Town = TownWithLenders;
    const Town town;
    rows::choose("Save the outfit I have now"); /* the page with the tie is not in the menu any more then */
    Town::pickFirstTie();
    waitForChange();
    test::press(buttons::circle);
    rows::choose("Tops");
    switchAllOff();
    Town::settle();
    CHECK(town.wardrobe.worn() == town.plain);
    CHECK_EQUAL(town.wardrobe.lent(), 0);
    undoAllOff();
    waitForChange();
    CHECK(town.wardrobe.worn() == town.withDark);
}

TEST(disablingAllModsLeavesTheTieOfAnOutfitOfTheGame) {
    test::start();
    using Town = TownWithScarf;
    constexpr uint32_t ownTie = 0xc2919766;
    Town town(FakeWardrobe::men);
    town.wardrobe.add(ownTie, ClothesSlot::Neckwear);
    const Ids own = {Town::blouse, Town::slacks, ownTie};
    town.wardrobe.wear(own);
    test::putRest(needs<outfitNeeds>);
    rows::choose("Accessories");
    CHECK(test::shows(">Navy, checked<"));
    switchAllOff();
    test::frames(100);
    CHECK(town.wardrobe.worn() == own);
}

TEST(givesATieBackBeforeAnotherBuildTakesOver) {
    test::start();
    using Town = TownWithLenders;
    const Town town;
    Town::pickFirstTie();
    waitForChange();
    test::game.host.shared->leave.isAsked = 1;
    test::frames(300);
    CHECK(test::game.host.shared->leave.stage == LeaveBox::Stage::Gone);
    CHECK(town.wardrobe.worn() == town.plain);
    CHECK_EQUAL(town.wardrobe.lent(), 0);
}

TEST(offersTheTiesOfMenOnlyToMen) {
    test::start();
    const TownWithLenders town(FakeWardrobe::women);
    rows::choose("Accessories");
    CHECK(test::shows("Watches"));
    CHECK(!test::shows("Tie"));
}

TEST(namesAnOutfit) {
    test::start();
    const Town town;
    fake::Keyboard::use();
    rows::choose("Save the outfit I have now");
    useAct(buttons::padRight, 2);
    fake::Keyboard::confirm("Work clothes");
    CHECK(test::shows(">Work clothes<"));
    useAct(buttons::padLeft, 1);
    CHECK(test::shows(">Work clothes is gone for good.<"));
    CHECK(test::choose("Yes"));
    CHECK_EQUAL(test::game.message, "It is deleted.");
    rows::choose("Save the outfit I have now");
    test::frame();
    CHECK(test::shows("Outfit 1 (for men, 4 pieces)"));
}

TEST(aSavedOutfitOnAHotkeyStaysWithItsSlot) {
    test::start();
    Town town;
    rows::choose("Save the outfit I have now");
    rows::choose("Save the outfit I have now");
    CHECK(rows::select("Outfit 2 (for men, 4 pieces)"));
    test::press(buttons::triangle);
    test::frame();
    CHECK(test::shows(">Add to: Outfit 2 (for men, 4 pieces)<"));
    CHECK(rows::choose("Hotkey"));
    CHECK(rows::choose("Square"));
    CHECK(findHotkey(RowPath("clothes_looks/my_outfits/slot_2")) >= 0);
    test::press(test::openCombo);
    CHECK(!isMenuOpen());

    const auto pressHotkey = [] {
        test::frame(buttons::r3 | buttons::r1);
        test::frame(buttons::r3 | buttons::r1 | buttons::square);
        test::frame();
    };
    town.wardrobe.wear({Vest, Shorts, Sneakers});
    pressHotkey();
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));

    test::openMenu();
    useAct(buttons::padLeft, 1);
    CHECK(test::choose("Yes"));
    test::press(test::openCombo);
    town.wardrobe.wear({Vest, Shorts, Sneakers});
    pressHotkey();
    CHECK_EQUAL(test::game.message, "This slot is empty.");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Vest, Shorts, Sneakers}));
}

TEST(asksBeforeAnOutfitIsLost) {
    test::start();
    Town town;
    rows::choose("Save the outfit I have now");
    town.wardrobe.wear({Vest, Sneakers});
    useAct(buttons::padRight, 1);
    CHECK(test::shows(">Replace what is saved here?<"));
    CHECK(test::shows("Outfit 1 (for men, 4 pieces) is gone for good."));
    CHECK(test::choose("Yes"));
    test::frame();
    CHECK(test::shows("Outfit 1 (for men, 2 pieces)"));
    useAct(buttons::padLeft, 1);
    CHECK(test::choose("Yes"));
    test::frame();
    CHECK(!test::shows("Outfit 1"));
}

TEST(keepsAnOutfitOn) {
    test::start();
    Town town;
    rows::choose("Lock outfit");
    test::frames(120);
    town.wardrobe.wear({Vest, Shorts, Sneakers});
    test::frames(120);
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
    rows::choose("Lock outfit");
}

TEST(changesClothesEveryFewSeconds) {
    constexpr size_t archetypeField = 0x20;
    constexpr size_t modelField = 0x60;
    alignas(8) static uint8_t archetype[0x80];
    static const void *const type = archetype;
    using Health = test::Recorded<natives::entityHealth>;
    test::start();
    Town town;
    Health::use();
    Health::result = 100;
    archetype[modelField] = 1;
    std::memcpy(fake::playerObject + archetypeField, &type, sizeof type);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeModel, modelField);
    const Ids own = {Beret, Vest, Shorts, Sneakers};
    town.wardrobe.wear(own);
    CHECK(rows::select("Random outfit every"));
    test::press(buttons::padRight);
    bool hasChanged = false;
    for (int32_t i = 0; i < 10; i++) {
        waitForChange();
        const Ids worn = town.wardrobe.worn();
        const auto wears = [&worn](uint32_t id) { return std::ranges::find(worn, id) != worn.end(); };
        hasChanged = hasChanged || worn != own; /* they may be the same by chance */
        CHECK(wears(Tee) || wears(Vest));
        CHECK(wears(Chinos) || wears(Shorts));
        town.wardrobe.wear(own);
        test::frames(310);
    }
    CHECK(hasChanged);
    test::press(buttons::padLeft);
    waitForChange();
    CHECK(town.wardrobe.worn() == own);
    test::frames(400);
    CHECK(town.wardrobe.worn() == own);
}

TEST(picksClothesWhileTheOutfitIsLocked) {
    test::start();
    const Town town;
    rows::choose("Lock outfit");
    rows::choose("Hats, masks & glasses");
    rows::choose("Hats");
    test::frames(120);
    CHECK(rows::select("Baseball cap"));
    test::press(buttons::padRight);
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Beret, Tee, Chinos, Sneakers}));
    test::frames(120);
    CHECK(town.wardrobe.worn() == Ids({Beret, Tee, Chinos, Sneakers}));
    test::press(buttons::circle);
    test::press(buttons::circle);
    rows::choose("Lock outfit");
}
