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
using CaseState = test::Recorded<menu::natives::policeCaseState>;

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
    Shades = 15,
    Aviators = 16,
    CatEyes = 17,
    Balaclava = 18,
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
        knownFaces.clear();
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
        for (const uint32_t glasses : {Shades, Aviators}) {
            wardrobe.sell(glasses, ClothesSlot::Sunglasses, FakeWardrobe::men);
        }
        wardrobe.sell(CatEyes, ClothesSlot::Sunglasses, FakeWardrobe::women);
        wardrobe.sell(Balaclava, ClothesSlot::Masks);
        wardrobe.setTagsOf(Balaclava, {static_cast<uint32_t>(HeadPart::Face)});
        wardrobe.wear({Cap, Tee, Chinos, Sneakers});
        Stars::use();
        Active::use();
        CaseState::use();
        test::put(
            menu::natives::policeKnowGarment, +[](NativeContext *context) {
                const NativeSlot *const args = context->args;
                CHECK_EQUAL(args[3].u, 0);
                CHECK(args[4].u != 0 && args[6].u != 0 && args[7].u == 0);
                const bool isKnown = known.contains(static_cast<uint32_t>(args[2].u));
                context->result[0].f = isKnown ? 1.0F : 0.0F;
            });
        test::put(
            menu::natives::policeKnowFace, +[](NativeContext *context) {
                const NativeSlot *const args = context->args;
                CHECK_EQUAL(args[2].u, 0);
                CHECK(args[3].u != 0 && args[5].u != 0 && args[6].u == 0);
                context->result[0].u = knownFaces.contains(args[0].u) ? 3 : 1;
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

    static uint64_t handleOf(const Person &person) { return person.handle().lo; }

    static inline std::set<uint32_t> known; /* to the police */
    static inline std::set<uint64_t> knownFaces;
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

void undo() {
    CHECK(rows::choose("Wear the old clothes again"));
    test::frames(150);
}

} // namespace

TEST(replacesOnlyWhatThePoliceKnow) {
    Town town;
    Town::known = {Cap, Tee};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Beret, Vest, Chinos, Sneakers}));

    undo();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Tee, Chinos, Sneakers}));
    CHECK(rows::choose("Wear the old clothes again"));
    CHECK_EQUAL(test::game.message, "There is nothing to undo.");
}

TEST(changesNothingThatThePoliceDoNotKnow) {
    Town town;
    const Ids before = town.wardrobe.worn();
    change();
    CHECK_EQUAL(test::game.message, "The police know neither your face nor your clothes.");
    CHECK(town.wardrobe.worn() == before);
}

TEST(neverPicksSomethingElseThatThePoliceKnow) {
    Town town;
    Town::known = {Cap, Beret, Chinos};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Tee, Jeans, Sneakers}));
}

TEST(picksSomethingThatLooksDifferent) {
    constexpr uint32_t inCream = 24;
    constexpr uint32_t inGrey = 25;
    constexpr uint32_t withoutColour = 26;
    Town town;
    for (const uint32_t tee : {inCream, inGrey, withoutColour}) {
        town.wardrobe.sell(tee, ClothesSlot::TShirts, FakeWardrobe::men);
    }
    town.wardrobe.setColourOf(Tee, ClothesColour::White);
    town.wardrobe.setColourOf(inCream, ClothesColour::Cream);
    town.wardrobe.setColourOf(inGrey, ClothesColour::Grey);
    town.wardrobe.setColourOf(Vest, ClothesColour::Black);
    Town::known = {Tee};
    for (int32_t i = 0; i < 8; i++) {
        change();
        CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Vest, Chinos, Sneakers}));
        undo();
    }
}

TEST(picksAClearColourForSomethingWithoutOne) {
    constexpr uint32_t first = 24;
    constexpr ClothesColour plain[] = {ClothesColour::White, ClothesColour::HeatherGrey, ClothesColour::Black,
                                       ClothesColour::Khaki, ClothesColour::Silver};
    Town town;
    for (uint32_t i = 0; i < std::size(plain); i++) {
        town.wardrobe.sell(first + i, ClothesSlot::TShirts, FakeWardrobe::men);
        town.wardrobe.setColourOf(first + i, plain[i]);
    }
    town.wardrobe.setColourOf(Vest, ClothesColour::Red);
    Town::known = {Tee};
    for (int32_t i = 0; i < 8; i++) {
        change();
        CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Vest, Chinos, Sneakers}));
        undo();
    }
}

TEST(knowsAColourByItsText) {
    constexpr uint32_t scarlet = 24;
    constexpr uint32_t inGreen = 25;
    Town town;
    town.wardrobe.sell(scarlet, ClothesSlot::TShirts, FakeWardrobe::men);
    town.wardrobe.sell(inGreen, ClothesSlot::TShirts, FakeWardrobe::men);
    town.wardrobe.name(Tee, "T-shirt", "Scarlet");
    town.wardrobe.name(scarlet, "Tank top", "Scarlet");
    town.wardrobe.setColourOf(scarlet, ClothesColour::Red);
    town.wardrobe.setColourOf(Vest, ClothesColour::Orange);
    town.wardrobe.setColourOf(inGreen, ClothesColour::Green);
    Town::known = {Tee};
    for (int32_t i = 0; i < 8; i++) {
        change();
        CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, inGreen, Chinos, Sneakers}));
        undo();
    }
}

TEST(picksSomethingSimilarWhenThereIsNothingElse) {
    Town town;
    town.wardrobe.setColourOf(Tee, ClothesColour::White);
    town.wardrobe.setColourOf(Vest, ClothesColour::Cream);
    Town::known = {Tee};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Vest, Chinos, Sneakers}));
}

TEST(neverLeavesSomebodyBare) {
    constexpr uint32_t alwaysOpen = 24;
    constexpr uint32_t buttoned = 6;
    Town town;
    town.wardrobe.sell(alwaysOpen, ClothesSlot::Shirts, FakeWardrobe::men);
    town.wardrobe.setStylesOf(alwaysOpen, {FakeWardrobe::usualStyle});
    town.wardrobe.setTagsOfStyle(alwaysOpen, FakeWardrobe::usualStyle, {FakeWardrobe::open});
    town.wardrobe.setStylesOf(Shirt, {FakeWardrobe::usualStyle, buttoned});
    town.wardrobe.setTagsOfStyle(Shirt, FakeWardrobe::usualStyle, {FakeWardrobe::open});
    town.wardrobe.setColourOf(Polo, ClothesColour::White);
    town.wardrobe.setColourOf(alwaysOpen, ClothesColour::Black); /* it would look different */
    Town::known = {Polo};
    for (int32_t i = 0; i < 6; i++) {
        town.wardrobe.wear({Polo, Chinos, Sneakers});
        change();
        CHECK(sorted(town.wardrobe.worn()) == Ids({Shirt, Chinos, Sneakers}));
        CHECK_EQUAL(town.wardrobe.styleOf(Shirt), buttoned);
    }
    Town::known = {Polo, Shirt};
    town.wardrobe.wear({Polo, Chinos, Sneakers});
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Polo, Chinos, Sneakers}));
}

TEST(hidesAKnownFaceBehindAHatAndSunglasses) {
    Town town;
    town.wardrobe.wear({Tee, Chinos});
    Town::knownFaces = {Town::handleOf(Player::current())};
    Town::known = {Beret, Shades};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Aviators, Tee, Chinos}));

    undo();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Tee, Chinos}));
}

TEST(keepsAHatThatThePoliceDoNotKnow) {
    Town town;
    Town::knownFaces = {Town::handleOf(Player::current())};
    Town::known = {Aviators, Tee};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Shades, Vest, Chinos, Sneakers}));

    undo();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Tee, Chinos, Sneakers}));
}

TEST(replacesAKnownHatAndGlasses) {
    Town town;
    town.wardrobe.wear({Cap, Shades, Tee, Chinos});
    Town::knownFaces = {Town::handleOf(Player::current())};
    Town::known = {Cap, Shades};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Beret, Aviators, Tee, Chinos}));

    undo();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Shades, Tee, Chinos}));
}

TEST(takesAMaskOffAKnownFace) {
    Town town;
    town.wardrobe.wear({Balaclava, Cap, Shades, Tee, Chinos});
    Town::known = {Balaclava};
    Town::knownFaces = {Town::handleOf(Player::current())};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Shades, Tee, Chinos}));

    undo();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Shades, Balaclava, Tee, Chinos}));
}

TEST(hidesTheFaceOfThePartner) {
    Town town;
    const Person partner = town.meet(lucia, 10.0F, {Blouse, Skirt});
    Town::knownFaces = {Town::handleOf(partner)};
    CHECK(rows::choose("Include my partner too"));
    change();
    CHECK(sorted(town.wardrobe.worn(partner)) == Ids({Bonnet, CatEyes, Blouse, Skirt}));
    CHECK(sorted(town.wardrobe.worn()) == Ids({Cap, Tee, Chinos, Sneakers}));

    undo();
    CHECK(sorted(town.wardrobe.worn(partner)) == Ids({Blouse, Skirt}));
    CHECK(rows::choose("Include my partner too"));
}

TEST(keepsOverallsOnOverAnotherShirt) {
    Town town;
    town.wardrobe.wear({Polo, Overall, Sneakers});
    Town::known = {Polo};
    change();
    CHECK(sorted(town.wardrobe.worn()) == Ids({Shirt, Sneakers, Overall}));
}

TEST(waitsWhileThePoliceSeeThePlayer) {
    constexpr uint32_t seen = 1;
    Town town;
    Town::known = {Cap};
    const Ids before = town.wardrobe.worn();
    Stars::result = 2;
    CaseState::result = seen;
    change();
    CHECK(town.wardrobe.worn() == before);

    Stars::result = 0; /* the stars are gone, but the police still search */
    test::frame();
    change();
    CHECK(town.wardrobe.worn() != before);
}

TEST(changesWithStarsWhileThePoliceDoNotSeeThePlayer) {
    for (const uint32_t state : {0U, 2U, 3U}) { /* on their way, and searching */
        Town town;
        Town::known = {Cap};
        Stars::result = 2;
        CaseState::result = state;
        change();
        CHECK(sorted(town.wardrobe.worn()) == Ids({Beret, Tee, Chinos, Sneakers}));
    }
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

    CHECK(rows::choose("Include my partner too"));
    change();
    CHECK(sorted(town.wardrobe.worn(partner)) == Ids({Top, Skirt}));
    CHECK(town.wardrobe.worn(stranger) == Ids({Tee, Chinos}));

    undo();
    CHECK(sorted(town.wardrobe.worn(partner)) == own);
    CHECK(rows::choose("Include my partner too"));
}

TEST(leavesAPartnerWhoIsFarAwayAlone) {
    Town town;
    const Ids own = {Blouse, Skirt};
    const Person partner = town.meet(lucia, 60.0F, own);
    Town::known = {Blouse};
    CHECK(rows::choose("Include my partner too"));
    change();
    CHECK(town.wardrobe.worn(partner) == own);
    CHECK(rows::choose("Include my partner too"));
}

TEST(leavesThePartnerAloneDuringAMission) {
    Town town;
    town.missions.setState(town.missions.add("First Things First", FakeMissions::story, FakeMissions::open), 1);
    const Ids own = {Blouse, Skirt};
    const Person partner = town.meet(lucia, 10.0F, own);
    Town::known = {Cap, Blouse};
    CHECK(rows::choose("Include my partner too"));
    change();
    CHECK(town.wardrobe.worn(partner) == own);
    CHECK(sorted(town.wardrobe.worn()) == Ids({Beret, Tee, Chinos, Sneakers}));
    CHECK(rows::choose("Include my partner too"));
}
