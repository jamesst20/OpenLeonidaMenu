#include "check.hpp"
#include "fake_wardrobe.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/parts.hpp"
#include "common/people.hpp"
#include "self/model.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

/* Clothes that the game gives the player while they wear the model of somebody else. */

using namespace ol;
using test::FakeWardrobe;

namespace {

using Health = test::Recorded<natives::entityHealth>;
using Ids = std::vector<uint32_t>;

constexpr uint64_t jason = 0xfbf1dae41545b75d;
constexpr uint64_t abel = hashOf("cs_abel");
constexpr ClothesSlot head{0x378ad10c};

enum PieceId : uint32_t {
    OwnHead = 100,
    OwnHair,
    Tee,
    Chinos,
    AbelHead = 200,
    AbelHair,
    Shirt,
    Jeans,
    Armour = 300,
    Cap
};

/* Both lists of the game for pieces are the same one, under two names. */
void share(OffsetId menuName, OffsetId baseName) {
    test::game.host.offsets[menuName.index] = baseName.raw();
}

class Town {
  public:
    Town() {
        test::start("keep_weapons=0\n");
        wardrobe.add(OwnHead, head);
        wardrobe.add(AbelHead, head);
        wardrobe.add(OwnHair, ClothesSlot::Hair);
        wardrobe.add(AbelHair, ClothesSlot::Hair);
        wardrobe.sell(Tee, ClothesSlot::TShirts, FakeWardrobe::men);
        wardrobe.sell(Shirt, ClothesSlot::Shirts, FakeWardrobe::men);
        wardrobe.sell(Chinos, ClothesSlot::Trousers, FakeWardrobe::men);
        wardrobe.sell(Jeans, ClothesSlot::Trousers, FakeWardrobe::men);
        wardrobe.sell(Armour, ClothesSlot::BodyArmour, FakeWardrobe::men);
        wardrobe.sell(Cap, ClothesSlot::Hats, FakeWardrobe::men);
        wardrobe.setOutfitOf(jason, own);
        wardrobe.setOutfitOf(abel, {AbelHead, AbelHair, Shirt, Jeans});
        wardrobe.wear(own);
        Health::use();
        Health::result = 100;
        bePlayer();
        share(menu::natives::partListOpen, natives::outfitDraftCreate);
        share(menu::natives::partListClose, natives::outfitDraftFree);
        share(menu::natives::partListCopyWorn, natives::outfitDraftCopy);
        share(menu::natives::partListCopyBody, natives::outfitDraftCopy);
        share(menu::natives::partListAdd, natives::outfitDraftAdd);
        share(menu::natives::partListRemove, natives::outfitDraftRemove);
        share(menu::addresses::parts, addresses::outfitPieces);
        share(menu::addresses::partFind, addresses::outfitPieceFind);
        share(menu::addresses::partLists, addresses::outfitDrafts);
        share(menu::addresses::partListLoad, addresses::outfitDraftLoad);
        test::putRest(needs<outfitNeeds, partListNeeds>);
        test::openMenu();
        rows::choose("Clothes & looks");
        playAsAbel();
    }

    /* As in a shop, or with the armour from the items wheel. */
    void dressInTheGame(Ids pieces) {
        pieces.insert(pieces.end(), own.begin(), own.end());
        wardrobe.wear(pieces);
        test::frames(300);
    }

    [[nodiscard]] bool wears(const Ids &pieces) const {
        const Ids worn = wardrobe.worn();
        return std::ranges::all_of(pieces, [&](uint32_t id) { return std::ranges::count(worn, id) == 1; });
    }

    const Ids own = {OwnHead, OwnHair, Tee, Chinos};
    FakeWardrobe wardrobe;

  private:
    static constexpr size_t archetypeField = 0x20;
    static constexpr size_t modelField = 0x60;

    void bePlayer() {
        const void *const type = archetype_;
        std::memcpy(archetype_ + modelField, &jason, sizeof jason);
        std::memcpy(fake::playerObject + archetypeField, &type, sizeof type);
        test::put(values::entityArchetype, archetypeField);
        test::put(values::archetypeModel, modelField);
    }

    void playAsAbel() {
        std::string group;
        for (const CatalogGroup &one : peopleGroups) {
            for (const CatalogEntry &entry : one.entries) {
                group =
                    entry.id == abel ? std::string(one.name) + " (" + std::to_string(one.entries.size()) + ")" : group;
            }
        }
        CHECK(rows::choose("Choose a character"));
        CHECK(rows::choose(group.c_str()));
        CHECK(rows::choose("Abel"));
        test::frames(300);
        CHECK(wears({AbelHead, AbelHair, Shirt, Jeans}));
        test::press(buttons::circle);
        test::press(buttons::circle);
    }

    alignas(8) uint8_t archetype_[0x80] = {};
};

} // namespace

TEST(keepsNewClothesOnSomebodyElse) {
    Town town;
    town.dressInTheGame({Armour});
    CHECK(hasOtherModel());
    CHECK(town.wears({AbelHead, AbelHair, Shirt, Jeans, Armour}));

    /* Those from before stay on with the next ones. */
    town.dressInTheGame({Armour, Cap});
    CHECK(town.wears({AbelHead, AbelHair, Shirt, Jeans, Armour, Cap}));
    town.dressInTheGame({Cap});
    CHECK(town.wears({AbelHead, AbelHair, Shirt, Jeans, Cap}));
    CHECK(!town.wears({Armour}));
}

TEST(wearsTheNewClothesOnTheWayBack) {
    Town town;
    town.dressInTheGame({Armour});
    CHECK(rows::choose("Back to my character"));
    test::frames(300);
    CHECK(town.wears({Armour}));
    CHECK(!hasOtherModel());
}

TEST(aReadyMadeOutfitComesWithoutThem) {
    Town town;
    town.dressInTheGame({Armour});
    CHECK(rows::choose("Reset my outfit"));
    test::frames(300);
    CHECK(town.wears({AbelHead, AbelHair, Shirt, Jeans}));
    CHECK(!town.wears({Armour}));
}
