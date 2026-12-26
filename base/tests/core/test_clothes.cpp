#include <iterator>

#include "check.hpp"
#include "fake_wardrobe.hpp"

/* What people wear, and how it is changed. */

using namespace ol;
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
