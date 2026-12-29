#include "check.hpp"
#include "fake_keyboard.hpp"
#include "fake_wardrobe.hpp"
#include "recorded.hpp"

#include "self/wardrobe.hpp"
#include "settings/settings.hpp"

#include "core/preview.hpp"
#include "core/shortcuts.hpp"

#include <algorithm>
#include <cstring>

/* The Wardrobe Menu, for a man in a town with few shops. */

using namespace ol;
using test::FakeWardrobe;

namespace {

enum PieceId : uint32_t {
    Cap = 10,
    Beret = 11,
    Tee = 20,
    Vest = 21,
    Plates = 22,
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
        test::choose("Self Menu");
        test::choose("Player Model Menu");
        test::choose("Wardrobe Menu");
    }

    FakeWardrobe wardrobe;
};

/* Only who wears body armour has room for some. */
struct ArmouredTown {
    ArmouredTown() {
        wardrobe.sell(Tee, ClothesSlot::TShirts, FakeWardrobe::men);
        wardrobe.sell(Plates, ClothesSlot::BodyArmour, FakeWardrobe::men);
        wardrobe.sell(Chinos, ClothesSlot::Trousers, FakeWardrobe::men);
        wardrobe.wear({Tee, Chinos});
        worn = &wardrobe;
        filled = 0;
        test::put(
            natives::pedMaxArmour, +[](NativeContext *context) {
                const bool hasArmour = std::ranges::count(worn->worn(), uint32_t{Plates}) > 0;
                context->result[0].u = hasArmour ? 0x42480000 : 0; /* 50.0 */
            });
        test::put(natives::pedSetArmour, +[](NativeContext * /*context*/) { filled++; });
        test::openMenu();
        test::choose("Self Menu");
    }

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
        test::choose("Self Menu");
        test::choose("Player Model Menu");
        test::choose("Wardrobe Menu");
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
        test::choose("Self Menu");
        test::choose("Player Model Menu");
        test::choose("Wardrobe Menu");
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
        test::choose("Accessories");
        CHECK(test::select("Tie"));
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
    test::choose("Refill armour");
    CHECK_EQUAL(ArmouredTown::filled, 0);
    test::frames(40);
    CHECK(town.wardrobe.worn() == Ids({Tee, Plates, Chinos}));
    CHECK_EQUAL(ArmouredTown::filled, 6);

    test::choose("Refill armour");
    CHECK_EQUAL(ArmouredTown::filled, 12);
    test::frames(400);
    CHECK_EQUAL(ArmouredTown::filled, 12);
    CHECK_EQUAL(town.wardrobe.drafts, 0);
}

TEST(picksTheColourOfAHatInPlace) {
    test::start();
    const Town town;
    test::choose("Hats, masks & glasses");
    test::choose("Hats");
    CHECK(test::shows("Black"));
    CHECK(test::select("Baseball cap"));
    test::press(buttons::padRight);
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Beret, Tee, Chinos, Sneakers}));
    CHECK_EQUAL(test::game.help, "White");
    test::choose("None");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Sneakers}));

    /* Now it only shows the colour, until Cross puts it on. */
    CHECK(test::select("Baseball cap"));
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
    test::choose("Hats, masks & glasses");
    test::choose("Hats");
    CHECK(!isPreviewVisible()); /* None */
    test::select("Baseball cap");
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
    test::choose("Bottoms & dresses");
    CHECK(test::shows("Trousers"));
    CHECK(!test::shows("Dresses"));
}

TEST(slidesThroughBeards) {
    test::start();
    const Town town;
    test::choose("Hair & beard");
    CHECK(test::select("Beard"));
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
    test::choose("Tattoos");
    test::choose("Left leg");
    test::choose("Rose");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers, Rose}));
    test::press(buttons::circle);
    test::choose("Remove all tattoos");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
}

TEST(aSecondPressTakesItOff) {
    test::start();
    const Town town;
    test::choose("Tattoos");
    test::choose("Left leg");
    test::choose("Rose");
    waitForChange();
    test::choose("Rose");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
    test::choose("Rose");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers, Rose}));

    test::press(buttons::circle);
    test::press(buttons::circle);
    test::choose("Hats, masks & glasses");
    test::choose("Hats");
    CHECK(test::choose("Baseball cap"));
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Sneakers, Rose}));
}

TEST(aSecondPressKeepsTheTrousersOn) {
    test::start();
    Town town;
    town.wardrobe.name(Chinos, "Chinos", "Beige");
    test::choose("Bottoms & dresses");
    test::choose("Trousers");
    CHECK(test::choose("Chinos"));
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
}

TEST(takesThingsOff) {
    test::start();
    const Town town;
    test::choose("Take off");
    CHECK(test::shows("Baseball cap"));
    test::choose("Baseball cap");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Sneakers}));
    test::press(buttons::circle);
    test::choose("Undo last change");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
}

TEST(savesAnOutfit) {
    test::start();
    Town town;
    CHECK(test::shows("Empty"));
    test::choose("Save current outfit here");
    test::frame();
    CHECK(test::shows("For men, 4 pieces"));
    town.wardrobe.wear({Vest, Shorts, Sneakers});
    test::choose("Wear saved outfit");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
}

TEST(putsAScarfOnAndTakesItOff) {
    test::start();
    using Town = TownWithScarf;
    const Town town;
    test::choose("Accessories");
    test::choose("Red scarf");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Town::blouse, Town::slacks, Town::scarf}));
    test::choose("Red scarf");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Town::blouse, Town::slacks}));
}

TEST(savesAScarfWithAnOutfit) {
    test::start();
    using Town = TownWithScarf;
    Town town;
    town.wardrobe.wear({Town::blouse, Town::slacks, Town::scarf});
    test::choose("Save current outfit here");
    test::frame();
    CHECK(test::shows("For women, 3 pieces"));
    town.wardrobe.wear({Town::blouse, Town::slacks});
    test::choose("Wear saved outfit");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Town::blouse, Town::slacks, Town::scarf}));
}

TEST(offersAScarfOnlyWhereItFits) {
    test::start();
    {
        const TownWithScarf town(FakeWardrobe::men);
        test::choose("Accessories");
        CHECK(test::shows("Watches"));
        CHECK(!test::shows("From an outfit of the story"));
    }
    test::start();
    const TownWithScarf town(FakeWardrobe::women, false);
    test::choose("Accessories");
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
    test::choose("Accessories");
    test::choose("Red scarf");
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
    CHECK_EQUAL(test::game.help, "It did not load. Try again.");
    CHECK(town.wardrobe.worn() == town.plain);
    CHECK_EQUAL(town.wardrobe.lent(), 0);
    Town::settle();
    CHECK(test::shows(">None<"));

    /* The game may lack one. */
    test::press(buttons::padRight);
    waitForChange();
    test::press(buttons::padRight);
    waitForChange();
    CHECK_EQUAL(test::game.help, "The game does not have this one.");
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
    test::choose("Tops");
    test::choose("Jackets");
    test::choose("None");
    waitForChange();
    CHECK(town.wardrobe.worn() == town.withDark);
    CHECK_EQUAL(town.wardrobe.styleOf(Town::dark), Town::overShirt);

    /* A jacket from the shops is worn in the usual way, over a T-shirt. */
    CHECK(test::choose("Suit jacket"));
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
    test::choose("Save current outfit here");
    test::frame();
    CHECK(test::shows("For men, 3 pieces"));
    town.wardrobe.wear(town.plain);
    Town::settle();
    CHECK_EQUAL(town.wardrobe.lent(), 0);
    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    CHECK(saved.find("outfit0=") != std::string::npos);

    test::start(saved.c_str());
    const Town later;
    test::choose("Wear saved outfit");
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
    test::choose("Save current outfit here");
    const Ids other = {Town::slacks, Town::jacket};
    town.wardrobe.wear(other);
    Town::settle();
    town.wardrobe.canLend = false;
    test::choose("Wear saved outfit");
    test::frames(100);
    CHECK(town.wardrobe.worn() == other);
    test::frames(210);
    CHECK_EQUAL(test::game.help, "It did not load. Try again.");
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
    test::choose("Undo last change");
    waitForChange();
    CHECK(town.wardrobe.worn() == town.withDark);
    CHECK_EQUAL(town.wardrobe.lent(), 1);
}

TEST(undoesNothingForSomebodyElse) {
    test::start();
    const Town town;
    CHECK(test::choose("Hats, masks & glasses"));
    CHECK(test::choose("Hats"));
    CHECK(test::choose("None"));
    waitForChange();
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::put(natives::playerHandle, +[](NativeContext *context) { context->result[0].u = 1; });
    test::put(
        addresses::entityObject,
        +[](const Handle * /*entity*/) { return reinterpret_cast<uintptr_t>(fake::playerObject); });
    CHECK(test::choose("Undo last change"));
    CHECK_EQUAL(test::game.help, "There is nothing to undo.");
}

TEST(locksAnOutfitWithATie) {
    test::start();
    using Town = TownWithLenders;
    Town town;
    Town::pickFirstTie();
    waitForChange();
    test::press(buttons::circle);
    test::choose("Lock outfit");
    test::frames(120);
    town.wardrobe.wear(town.plain);
    town.wardrobe.canLend = false; /* a slow one */
    test::frames(200);
    town.wardrobe.canLend = true;
    test::frames(120);
    CHECK(town.wardrobe.worn() == town.withDark);
    CHECK_EQUAL(town.wardrobe.lent(), 1);

    /* The lock does not bring back what the user takes off. */
    test::choose("Accessories");
    CHECK(test::select("Tie"));
    test::press(buttons::padLeft);
    test::frames(300);
    CHECK(town.wardrobe.worn() == town.plain);
    CHECK_EQUAL(town.wardrobe.lent(), 0);
    test::press(buttons::circle);
    test::choose("Lock outfit");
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
    test::choose("Save current outfit here"); /* the page with the tie is not in the menu any more then */
    Town::pickFirstTie();
    waitForChange();
    test::press(buttons::circle);
    test::choose("Tops");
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
    test::choose("Accessories");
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
    test::choose("Accessories");
    CHECK(test::shows("Watches"));
    CHECK(!test::shows("Tie"));
}

TEST(namesAnOutfit) {
    test::start();
    const Town town;
    fake::Keyboard::use();
    test::choose("Save current outfit here");
    test::choose("Name this slot");
    fake::Keyboard::confirm("Work clothes");
    CHECK(test::shows(">Work clothes<"));
    test::choose("Clear this slot");
    test::choose("Clear this slot"); /* the first press only asks */
    test::choose("Save current outfit here");
    test::frame();
    CHECK(test::shows("For men, 4 pieces"));
}

TEST(aSavedOutfitOnAHotkeyStaysWithItsSlot) {
    test::start();
    Town town;
    CHECK(test::select("Slot"));
    test::press(buttons::padRight);
    test::choose("Save current outfit here");
    test::select("Wear saved outfit");
    test::press(buttons::triangle);
    test::frame();
    CHECK(test::shows(">Add to: For men, 4 pieces<"));
    CHECK(test::choose("Hotkey"));
    CHECK(test::choose("Square"));
    CHECK(findHotkey(RowPath("self_menu/player_model_menu/wardrobe_menu/all_saved_outfits/slot_2")) >= 0);
    test::press(buttons::circle);
    test::select("Slot");
    test::press(buttons::padLeft); /* an empty one */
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
    test::select("Slot");
    test::press(buttons::padRight);
    test::choose("Clear this slot");
    test::choose("Clear this slot"); /* the first press only asks */
    test::press(test::openCombo);
    town.wardrobe.wear({Vest, Shorts, Sneakers});
    pressHotkey();
    CHECK_EQUAL(test::game.help, "This slot is empty.");
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Vest, Shorts, Sneakers}));
}

TEST(asksBeforeAnOutfitIsLost) {
    test::start();
    Town town;
    test::choose("Save current outfit here");
    town.wardrobe.wear({Vest, Sneakers});
    test::choose("Save current outfit here");
    CHECK(test::game.help.find("Press again to replace") != std::string::npos);
    CHECK(test::shows("For men, 4 pieces"));
    test::choose("Save current outfit here");
    test::frame();
    CHECK(test::shows("For men, 2 pieces"));
    test::choose("Clear this slot");
    test::choose("Clear this slot");
    test::frame();
    CHECK(test::shows("Empty"));
}

TEST(keepsAnOutfitOn) {
    test::start();
    Town town;
    test::choose("Lock outfit");
    test::frames(120);
    town.wardrobe.wear({Vest, Shorts, Sneakers});
    test::frames(120);
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Sneakers}));
    test::choose("Lock outfit");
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
    CHECK(test::select("Random outfit every"));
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
    test::choose("Lock outfit");
    test::choose("Hats, masks & glasses");
    test::choose("Hats");
    test::frames(120);
    CHECK(test::select("Baseball cap"));
    test::press(buttons::padRight);
    waitForChange();
    CHECK(town.wardrobe.worn() == Ids({Beret, Tee, Chinos, Sneakers}));
    test::frames(120);
    CHECK(town.wardrobe.worn() == Ids({Beret, Tee, Chinos, Sneakers}));
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::choose("Lock outfit");
}
