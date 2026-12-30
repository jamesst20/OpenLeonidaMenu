#include "check.hpp"
#include "fake_missions.hpp"
#include "fake_script.hpp"
#include "fake_street.hpp"
#include "fake_wardrobe.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/people.hpp"
#include "who/who.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <set>

/* Changing out of the clothes that the police look for. */

using namespace ol;
using test::FakeWardrobe;

namespace {

using Street = FakeStreet;
using Ids = std::vector<uint32_t>;
using Stars = test::Recorded<natives::wantedLevel>;
using Active = test::Recorded<menu::natives::policeActive>;
using Hidden = test::Recorded<menu::natives::policeHiddenTime>;

enum PieceId : uint32_t {
    Cap = 10,
    Beret = 11,
    Bonnet = 12,
    Tee = 20,
    Vest = 21,
    Polo = 22,
    Shirt = 23,
    Chinos = 30,
    Jeans = 31,
    Sneakers = 40,
    Overall = 50,
    Blouse = 70,
    Top = 71,
    Skirt = 72,
    Kilt = 73,
};

constexpr uint64_t jason = hashOf("player_story000_01");
constexpr uint64_t lucia = hashOf("player_story000_00");
constexpr uint64_t manOfTheHotel = hashOf("s_m_x_aa_hotelstaffcasual_00");

/* The start of a model's data, where FakeStreet has the species. */
struct Archetype {
    uint32_t species = 0xf6a70676;
    uint32_t unknown[23] = {};
    uint64_t model = 0;
    uint32_t unknown2[6] = {};
};

/* The game has to run before the wardrobe is there. */
struct RunningGame {
    RunningGame() {
        test::start();
        Street::use();
        Street::Entities::listAs(EntityKind::Person);
        test::Recorded<menu::natives::pedGroup>::use();
        test::putRest(needs<who::needed, personNeeds>);
    }
};

/* Jason in a town with some shops, and police who may know garments of anybody. */
class Town : RunningGame {
  public:
    Town() {
        known.clear();
        archetypes_[0].model = jason;
        const Archetype *const own = archetypes_.data();
        std::memcpy(fake::playerObject + archetypeField, &own, sizeof own);
        for (const uint32_t cap : {Cap, Beret}) {
            wardrobe.sell(cap, ClothesSlot::Hats, FakeWardrobe::men);
        }
        wardrobe.sell(Bonnet, ClothesSlot::Hats, FakeWardrobe::women);
        wardrobe.sell(Tee, ClothesSlot::TShirts, FakeWardrobe::men);
        wardrobe.sell(Vest, ClothesSlot::TShirts, FakeWardrobe::men);
        wardrobe.sell(Polo, ClothesSlot::Shirts, FakeWardrobe::men);
        wardrobe.sell(Shirt, ClothesSlot::Shirts, FakeWardrobe::men);
        wardrobe.sell(Chinos, ClothesSlot::Trousers, FakeWardrobe::men);
        wardrobe.sell(Jeans, ClothesSlot::Trousers, FakeWardrobe::men);
        wardrobe.sell(Sneakers, ClothesSlot::Shoes, FakeWardrobe::men);
        wardrobe.sell(Overall, ClothesSlot::Overalls, FakeWardrobe::men);
        wardrobe.sell(Blouse, ClothesSlot::Shirts, FakeWardrobe::women);
        wardrobe.sell(Top, ClothesSlot::Shirts, FakeWardrobe::women);
        wardrobe.sell(Skirt, ClothesSlot::Skirts, FakeWardrobe::women);
        wardrobe.sell(Kilt, ClothesSlot::Skirts, FakeWardrobe::women);
        wardrobe.wear({Cap, Tee, Chinos, Sneakers});
        Stars::use();
        Active::use();
        Hidden::use();
        test::put(
            menu::natives::policeKnowGarment, +[](NativeContext *context) {
                const NativeSlot *const args = context->args;
                CHECK_EQUAL(args[3].u, 0);
                CHECK(args[4].u != 0 && args[6].u != 0 && args[7].u == 0);
                const bool isKnown = known.contains(static_cast<uint32_t>(args[2].u));
                context->result[0].f = isKnown ? 1.0F : 0.0F;
            });
        test::openMenu();
        CHECK(rows::choose("Police & stealth"));
    }

    Person meet(uint64_t model, float metres, const Ids &clothes) {
        const int32_t slot = Street::next;
        const Person person = Street::addPerson(fake::playerPosition + Vec3{.x = metres});
        Archetype &archetype = archetypes_.at(static_cast<size_t>(slot) + 1);
        archetype.model = model;
        Street::Entities::set(slot, archetypeField, static_cast<const Archetype *>(&archetype));
        wardrobe.wear(person, clothes);
        return person;
    }

    static inline std::set<uint32_t> known; /* to the police */
    FakeMissions missions;
    FakeWardrobe wardrobe;

  private:
    static constexpr size_t archetypeField = 0x20;
    std::array<Archetype, Street::size + 1> archetypes_ = {};
};

Ids sorted(Ids ids) {
    std::ranges::sort(ids);
    return ids;
}

void change() {
    CHECK(rows::choose("Change into other clothes"));
    test::frames(150);
}

} // namespace

TEST(replacesOnlyWhatThePoliceKnow) {
    Town town;
    Town::known = {Cap, Tee};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Beret, Vest, Chinos, Sneakers}));

    CHECK(rows::choose("Wear the old clothes again"));
    test::frames(150);
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Tee, Chinos, Sneakers}));
    CHECK(rows::choose("Wear the old clothes again"));
    CHECK_EQUAL(test::game.message, "There is nothing to undo.");
}

TEST(changesNothingThatThePoliceDoNotKnow) {
    Town town;
    const Ids before = town.wardrobe.worn();
    change();
    CHECK_EQUAL(test::game.message, "The police do not know these clothes.");
    CHECK(town.wardrobe.worn() == before);
}

TEST(neverPicksSomethingElseThatThePoliceKnow) {
    Town town;
    Town::known = {Cap, Beret, Chinos};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Tee, Jeans, Sneakers}));
}

TEST(keepsOverallsOnOverAnotherShirt) {
    Town town;
    town.wardrobe.wear({Polo, Overall, Sneakers});
    Town::known = {Polo};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Shirt, Sneakers, Overall}));
}

TEST(waitsUntilThePoliceLoseSight) {
    Town town;
    Town::known = {Cap};
    const Ids before = town.wardrobe.worn();
    Stars::result = 2;
    change();
    CHECK(town.wardrobe.worn() == before);

    Hidden::result = __builtin_bit_cast(uint32_t, 4.0F);
    test::frame();
    change();
    CHECK(town.wardrobe.worn() != before);
}

TEST(leavesThePartnerAloneUnlessAsked) {
    Town town;
    const Ids own = {Blouse, Skirt};
    const Person partner = town.meet(lucia, 10.0F, own);
    const Person stranger = town.meet(manOfTheHotel, 5.0F, {Tee, Chinos});
    Town::known = {Tee, Blouse};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Vest, Chinos, Sneakers}));
    CHECK(town.wardrobe.worn(partner) == own);

    CHECK(rows::choose("My partner too"));
    change();
    CHECK(sorted(town.wardrobe.worn(partner)) == Ids({Top, Skirt}));
    CHECK(town.wardrobe.worn(stranger) == Ids({Tee, Chinos}));

    CHECK(rows::choose("Wear the old clothes again"));
    test::frames(150);
    CHECK(sorted(town.wardrobe.worn(partner)) == own);
    CHECK(rows::choose("My partner too"));
}

TEST(leavesAPartnerWhoIsFarAwayAlone) {
    Town town;
    const Ids own = {Blouse, Skirt};
    const Person partner = town.meet(lucia, 60.0F, own);
    Town::known = {Blouse};
    CHECK(rows::choose("My partner too"));
    change();
    CHECK(town.wardrobe.worn(partner) == own);
    CHECK(rows::choose("My partner too"));
}

TEST(leavesThePartnerAloneDuringAMission) {
    Town town;
    town.missions.setState(town.missions.add("First Things First", FakeMissions::story, FakeMissions::open), 1);
    const Ids own = {Blouse, Skirt};
    const Person partner = town.meet(lucia, 10.0F, own);
    Town::known = {Cap, Blouse};
    CHECK(rows::choose("My partner too"));
    change();
    CHECK(town.wardrobe.worn(partner) == own);
    CHECK(sorted(town.wardrobe.worn()) == Ids({Beret, Tee, Chinos, Sneakers}));
    CHECK(rows::choose("My partner too"));
}
