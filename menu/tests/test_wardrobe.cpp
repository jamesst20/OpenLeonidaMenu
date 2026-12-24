#include "check.hpp"
#include "fake_wardrobe.hpp"

/* The Wardrobe Menu, for a man in a town with few shops. */

using namespace ol;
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
        test::choose("Self Menu");
        test::choose("Player Model Menu");
        test::choose("Wardrobe Menu");
    }

    FakeWardrobe wardrobe;
};

/* The game needs a moment for each change. */
void waitForChange() {
    test::frames(3);
}

} // namespace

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
