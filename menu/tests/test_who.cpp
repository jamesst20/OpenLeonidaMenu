#include "check.hpp"
#include "fake_arrows.hpp"
#include "fake_script.hpp"
#include "fake_street.hpp"
#include "fake_wardrobe.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "animations/people.hpp"
#include "bodyguard/bodyguard.hpp"
#include "bodyguard/lookalike.hpp"
#include "common/fight.hpp"
#include "common/locked_choice.hpp"
#include "common/people.hpp"
#include "self/others_dresser.hpp"
#include "who/who.hpp"

#include <algorithm>
#include <array>
#include <cstring>

/* Whom a page is about, and the clothes and animations of others. */

using namespace ol;
using test::FakeWardrobe;

namespace {

using Street = FakeStreet;
using Ids = std::vector<uint32_t>;
using Change = LockedChoice::Change;

enum PieceId : uint32_t {
    Cap = 10,
    Tee = 20,
    Polo = 21,
    Chinos = 30,
    Jeans = 31,
    Goatee = 50,
    Rose = 60,
    Blouse = 70,
    Skirt = 71,
    Unknown = 99,
};

constexpr uint64_t jason = hashOf("player_story000_01");
constexpr uint64_t lucia = hashOf("player_story000_00");
constexpr uint64_t manOfTheHotel = hashOf("s_m_x_aa_hotelstaffcasual_00");
constexpr uint64_t womanOfTheHotel = hashOf("s_f_x_aa_hotelstaffcasual_00");
constexpr uint64_t mandy = hashOf("cs_mandy"); /* whose name does not say that she is a woman */
constexpr uint64_t kid = hashOf("cs_tomas_kid");
constexpr uint32_t maleBody = 0xd62bb082;
constexpr uint32_t femaleBody = 0x5dd85727;
constexpr uint64_t nudist = hashOf("a_m_m_aa_nudist_nude_mixed_mid_00");

/* The start of a model's data, where FakeStreet has the species. */
struct Archetype {
    uint32_t species = 0xf6a70676;
    uint32_t unknown[23] = {};
    uint64_t model = 0;
    uint32_t body = 0;
    uint32_t unknown2[5] = {};
};

/* The game has to run before the wardrobe is there. */
struct RunningGame {
    RunningGame() {
        test::start();
        Street::use();
        Street::Entities::listAs(EntityKind::Person);
        test::Recorded<menu::natives::pedGroup>::use();
        test::put(menu::values::archetypeBody, offsetof(Archetype, body));
        test::putRest(needs<who::needed, personNeeds>);
    }
};

/* The player as Jason in a town with some shops, and people in a row to the east. */
class Town : RunningGame {
  public:
    Town() {
        be(jason);
        wardrobe.sell(Cap, ClothesSlot::Hats, FakeWardrobe::men);
        wardrobe.sell(Tee, ClothesSlot::TShirts, FakeWardrobe::men);
        wardrobe.sell(Polo, ClothesSlot::Shirts, FakeWardrobe::men);
        wardrobe.sell(Chinos, ClothesSlot::Trousers, FakeWardrobe::men);
        wardrobe.sell(Jeans, ClothesSlot::Trousers, FakeWardrobe::men);
        wardrobe.sell(Blouse, ClothesSlot::Shirts, FakeWardrobe::women);
        wardrobe.sell(Skirt, ClothesSlot::Skirts, FakeWardrobe::women);
        wardrobe.sell(Rose, ClothesSlot{textKeyOf("tattoolegkneelt")}, 0, FakeWardrobe::body, FakeWardrobe::tattoo);
        wardrobe.add(Goatee, ClothesSlot::Beard);
        wardrobe.name(Cap, "Baseball cap", "Black");
        wardrobe.name(Tee, "Plain tee", "Red");
        wardrobe.name(Polo, "Polo shirt", "Red");
        wardrobe.name(Chinos, "Chinos", "Beige");
        wardrobe.name(Jeans, "Jeans", "Blue");
        wardrobe.name(Rose, "Outline", "Rose");
        wardrobe.wear({Tee, Chinos});
    }

    void be(uint64_t model, uint32_t body = 0) {
        const Archetype *const own = &archetypes_[0];
        archetypes_[0].model = model;
        archetypes_[0].body = body;
        std::memcpy(fake::playerObject + archetypeField, &own, sizeof own);
    }

    Person meet(uint64_t model, float metres, const Ids &clothes = {Tee, Chinos}, uint32_t body = 0) {
        const int32_t slot = Street::next;
        const Person person = Street::addPerson(fake::playerPosition + Vec3{.x = metres});
        Archetype &archetype = archetypes_.at(static_cast<size_t>(slot) + 1);
        archetype.model = model;
        archetype.body = body;
        Street::Entities::set(slot, archetypeField, static_cast<const Archetype *>(&archetype));
        wardrobe.wear(person, clothes);
        return person;
    }

    static void walkTo(const Person &person, float metres) {
        const auto slot = static_cast<int32_t>(person.handle().lo - Street::Entities::firstHandle);
        Street::place(slot, fake::playerPosition + Vec3{.x = metres});
    }

    static void leave(const Person &person) {
        reinterpret_cast<void (*)(uintptr_t)>(addresses::entityDelete.get())(person.object());
        CHECK(!person);
    }

    static void openLooks() {
        test::openMenu();
        CHECK(rows::choose("Clothes & looks"));
        CHECK(rows::choose("Clothes & looks"));
        test::frame();
    }

    FakeWardrobe wardrobe;

  private:
    static constexpr size_t archetypeField = 0x20;
    std::array<Archetype, Street::size + 1> archetypes_ = {};
};

void turn(const char *row, int32_t steps) {
    CHECK(rows::select(row));
    for (int32_t i = 0; i < steps; i++) {
        test::press(buttons::padRight);
    }
}

/* From Jason, who is the first one. */
void chooseLucia() {
    turn("Who", 1);
}

void chooseCrowd(int32_t howMany = 0) {
    turn("Who", 2);
    turn("Which ones", howMany);
}

/* Enough for a change of clothes, and for the menu to look at them afterwards. */
void settle() {
    test::frames(100);
}

void putOn(const char *group, const char *slot, const char *garment) {
    CHECK(rows::choose(group));
    CHECK(rows::choose(slot));
    CHECK(rows::choose(garment));
    settle();
    test::press(buttons::circle);
    test::press(buttons::circle);
}

bool isChosen(const Person &person) {
    // NOLINTNEXTLINE(readability-use-anyofallof): the list has no iterators of the standard library
    for (const Person &other : who::others()) {
        if (other == person) {
            return true;
        }
    }
    return false;
}

Entity entity(uint64_t number) {
    return Entity(Handle{.lo = number, .hi = 1});
}

LockedChoice::Entities entities(std::initializer_list<uint64_t> numbers) {
    LockedChoice::Entities list;
    for (const uint64_t number : numbers) {
        list.add(entity(number));
    }
    return list;
}

/* Everybody is there but this one. */
auto without(uint64_t number) {
    return [number](const Entity &one) { return one != entity(number); };
}

} // namespace

/* --- The choice by itself -------------------------------------------------------------------- */

TEST(choosesAsManyAsWanted) {
    const auto near = entities({1, 2, 3, 4, 5, 6});
    LockedChoice choice;
    choice.choose(HowMany::Nearest, near);
    CHECK_EQUAL(choice.entities().size(), 1);
    CHECK(choice.has(entity(1)));
    choice.choose(HowMany::Three, near);
    CHECK_EQUAL(choice.entities().size(), 3);
    choice.choose(HowMany::Five, near);
    CHECK_EQUAL(choice.entities().size(), 5);
    CHECK(!choice.has(entity(6)));
    choice.choose(HowMany::All, near);
    CHECK_EQUAL(choice.entities().size(), 6);
    choice.choose(HowMany::Picked, near);
    CHECK(choice.isEmpty());
}

TEST(theChoiceStaysTheSame) {
    LockedChoice choice;
    choice.choose(HowMany::Nearest, entities({1, 2}));
    const auto change = choice.update([](const Entity &) { return true; }, [] { return entities({2, 1}); });
    CHECK(change == Change::None);
    CHECK(choice.has(entity(1)));
}

TEST(somebodyElseTakesThePlaceOfWhoIsGone) {
    LockedChoice choice;
    choice.choose(HowMany::Three, entities({1, 2, 3, 4}));
    CHECK(choice.update(without(2), [] { return entities({4, 1, 3}); }) == Change::Replaced);
    CHECK_EQUAL(choice.entities().size(), 3);
    CHECK(choice.has(entity(1)) && choice.has(entity(3)) && choice.has(entity(4)));

    CHECK(choice.update(without(1), [] { return entities({3, 4}); }) == Change::Fewer);
    choice.choose(HowMany::Nearest, entities({1}));
    CHECK(choice.update(without(1), [] { return entities({}); }) == Change::Nobody);
    CHECK(choice.isEmpty());
}

TEST(nobodyJoinsAllOrThePickedOnes) {
    LockedChoice choice;
    choice.choose(HowMany::All, entities({1, 2, 3}));
    CHECK(choice.update(without(2), [] { return entities({1, 3, 4}); }) == Change::Fewer);
    CHECK(!choice.has(entity(4)));

    choice.choose(HowMany::Picked, {});
    CHECK(choice.toggle(entity(1)));
    CHECK(choice.toggle(entity(2)));
    CHECK(!choice.toggle(entity(2)));
    CHECK(choice.update(without(1), [] { return entities({3}); }) == Change::Nobody);
}

/* --- The rows -------------------------------------------------------------------------------- */

TEST(thePageIsAboutThePlayerAtFirst) {
    Town town;
    town.meet(manOfTheHotel, 3.0F);
    Town::openLooks();
    CHECK(test::shows(">Jason<"));
    CHECK(!test::shows(">Which ones<"));
    CHECK(who::isPlayer());
    CHECK(rows::select("Adult"));
    CHECK(!test::shows(">Look like me<"));
}

TEST(theOtherCharacterIsThePlayerToo) {
    Town town;
    town.be(lucia);
    Town::openLooks();
    CHECK(test::shows(">Lucia<"));
    CHECK(who::isPlayer());
}

TEST(hidesWhatIsOnlyForThePlayer) {
    Town town;
    town.meet(manOfTheHotel, 3.0F);
    Town::openLooks();
    chooseCrowd();
    for (const char *const row :
         {"Body shape", "Be somebody else", "Lock outfit", "Random outfit every", "Reset my outfit"}) {
        CHECK(!test::select(row));
    }
    CHECK(test::select("Adult"));
    CHECK(test::select("My outfits")); /* the last one */
    CHECK(!test::shows(">Options<"));
    CHECK(test::select("Look like me"));
    CHECK(test::choose("Clothes"));
    CHECK(!test::select("Take off"));
    test::press(buttons::circle);
    CHECK(test::choose("Face"));
    CHECK(!test::select("Shape of the face"));
    test::press(buttons::circle);
    CHECK(test::choose("My outfits"));
    CHECK(test::choose("Save the outfit I have now"));
    CHECK(test::game.message.find("Only your own outfit") != std::string::npos);
    CHECK(test::shows(">1/1<"));
}

TEST(theChosenOneStaysTheSameOnThePagesBelow) {
    Town town;
    const Person first = town.meet(manOfTheHotel, 3.0F);
    const Person second = town.meet(manOfTheHotel, 6.0F);
    Town::openLooks();
    chooseCrowd();
    CHECK(isChosen(first));
    Town::walkTo(second, 1.0F);
    CHECK(rows::choose("Clothes"));
    settle();
    CHECK(rows::choose("Tops"));
    settle();
    CHECK(isChosen(first));
    CHECK(!isChosen(second));

    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(rows::select("Which ones"));
    test::press(buttons::cross); /* chooses again */
    CHECK(isChosen(second));
}

TEST(theChosenOnesHaveAnArrow) {
    Town town;
    town.meet(manOfTheHotel, 3.0F);
    town.meet(manOfTheHotel, 6.0F);
    FakeArrows::use();
    Town::openLooks();
    CHECK_EQUAL(FakeArrows::inAFrame(), 0);
    chooseCrowd();
    CHECK_EQUAL(FakeArrows::inAFrame(), 1);
    turn("Which ones", 1);
    CHECK_EQUAL(FakeArrows::inAFrame(), 2);
}

TEST(leavingThePageGoesBackToThePlayer) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    Town::openLooks();
    chooseCrowd(1);
    CHECK(isChosen(man));
    test::press(buttons::circle);
    test::frame();
    CHECK(who::isPlayer());
    CHECK(rows::choose("Clothes & looks"));
    test::frame();
    CHECK(who::isPlayer());
    CHECK(test::shows(">Jason<"));
    CHECK(test::select("Adult"));
}

TEST(aClosedMenuIsAboutThePlayer) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    Town::openLooks();
    chooseCrowd();
    test::press(test::openCombo);
    test::frame();
    CHECK(who::isPlayer());
    CHECK(!who::isNobody);
    test::press(test::openCombo);
    test::frame();
    CHECK(isChosen(man));
}

TEST(somebodyElseIsChosenWhenTheyAreGone) {
    Town town;
    const Person first = town.meet(manOfTheHotel, 3.0F);
    const Person second = town.meet(manOfTheHotel, 6.0F);
    Town::openLooks();
    chooseCrowd();
    Town::leave(first);
    settle();
    CHECK(isChosen(second));
    CHECK_EQUAL(test::game.message, "Somebody you chose is gone. Look who has the arrow now.");
    Town::leave(second);
    settle();
    CHECK(who::isNobody);
    CHECK(who::isOthers()); /* and not the player all at once */
    CHECK_EQUAL(test::game.message, "Nobody you chose is here any more. Choose again.");
    CHECK(rows::choose("Random outfit"));
    settle();
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos}));
}

TEST(tellsThatTheOtherCharacterIsNotHere) {
    Town town;
    town.meet(manOfTheHotel, 3.0F);
    Town::openLooks();
    chooseLucia();
    CHECK_EQUAL(test::game.message, "Lucia is not here.");
    CHECK(who::isNobody);
    CHECK(!test::shows(">Which ones<"));
    const Person other = town.meet(lucia, 60.0F, {Blouse, Skirt});
    settle();
    CHECK(isChosen(other));
}

TEST(followsTheCharacterWhoIsPlayed) {
    Town town;
    town.meet(lucia, 3.0F, {Blouse, Skirt});
    Town::openLooks();
    chooseLucia();
    CHECK(who::isOthers());
    town.be(lucia);
    test::frames(2);
    CHECK(who::isPlayer());
    CHECK(test::shows(">Lucia<"));
}

TEST(allBodyguardsAreChosenWhereverTheyAre) {
    Town town;
    static uintptr_t emptyGroupTable = 0;
    test::put(menu::addresses::personGroups, &emptyGroupTable);
    test::putRest(needs<fightNeeds, friendNeeds, Person::followNeeds, natives::pedAccuracy>);
    const Person guard = town.meet(manOfTheHotel, 90.0F);
    const Person man = town.meet(manOfTheHotel, 3.0F);
    Town::openLooks();
    addGuard(guard);
    turn("Who", 3);
    turn("Which ones", 3);
    CHECK(isChosen(guard));
    CHECK(!isChosen(man));
    CHECK(rows::choose("Clothes"));
    putOn("Hats, masks & glasses", "Hats", "Baseball cap");
    CHECK(town.wardrobe.worn(guard) == Ids({Cap, Tee, Chinos}));
    CHECK(rows::choose("Remove all bodyguards"));
}

TEST(theGameKnowsWhoIsAWoman) {
    Town town;
    const Person woman = town.meet(mandy, 1.0F, {Unknown}, femaleBody);
    const Person nobodyKnows = town.meet(mandy, 2.0F, {Unknown});
    CHECK(sexOf(woman) == Sex::Female);
    CHECK(sexOf(nobodyKnows) == Sex::Unknown);
    CHECK(mayBeDressed(woman));
    CHECK(!mayBeDressed(nobodyKnows));
}

TEST(someAreNeverOffered) {
    Town town;
    const Person child = town.meet(kid, 1.0F);
    const Person bare = town.meet(nudist, 2.0F, {});
    const Person stranger = town.meet(0x1234, 3.0F);
    const Person other = town.meet(lucia, 4.0F, {Blouse, Skirt});
    const Person man = town.meet(manOfTheHotel, 5.0F);
    town.meet(manOfTheHotel, 80.0F);
    Town::openLooks();
    chooseCrowd(3);
    CHECK_EQUAL(who::others().size(), 1);
    CHECK(isChosen(man));
    for (const Person &person : {child, bare, stranger}) {
        CHECK(!mayBeDressed(person));
        CHECK(!othersDresser.putOn(person, {.id = Cap, .slot = ClothesSlot::Hats}));
    }
    CHECK(mayBeDressed(other)); /* but as Lucia, not as one of the crowd */
}

TEST(picksPeopleFromAList) {
    Town town;
    const Person first = town.meet(manOfTheHotel, 3.0F);
    const Person second = town.meet(womanOfTheHotel, 6.0F, {Blouse, Skirt});
    Town::openLooks();
    chooseCrowd(4);
    CHECK(who::isNobody);
    CHECK(rows::choose("Pick people"));
    test::press(buttons::padDown);
    test::press(buttons::cross);
    CHECK(!isChosen(first));
    CHECK(isChosen(second));
    CHECK(!who::isNobody);
    test::press(buttons::cross);
    CHECK(who::isNobody);
}

/* --- Their clothes --------------------------------------------------------------------------- */

TEST(dressesSomebodyElseAndNotThePlayer) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    const Person other = town.meet(manOfTheHotel, 6.0F);
    Town::openLooks();
    chooseCrowd();
    CHECK(rows::choose("Clothes"));
    putOn("Hats, masks & glasses", "Hats", "Baseball cap");
    CHECK(town.wardrobe.worn(man) == Ids({Cap, Tee, Chinos}));
    CHECK(town.wardrobe.worn(other) == Ids({Tee, Chinos}));
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos}));
    CHECK_EQUAL(town.wardrobe.drafts, 0);

    test::press(buttons::circle);
    CHECK(rows::choose("Undo last change"));
    settle();
    CHECK(town.wardrobe.worn(man) == Ids({Tee, Chinos}));
}

TEST(everyChosenOneGetsWhatFits) {
    Town town;
    const Person first = town.meet(manOfTheHotel, 3.0F);
    const Person woman = town.meet(womanOfTheHotel, 5.0F, {Blouse, Skirt});
    const Person second = town.meet(manOfTheHotel, 6.0F);
    Town::openLooks();
    chooseCrowd(1);
    CHECK(rows::choose("Clothes"));
    putOn("Bottoms & dresses", "Trousers", "Jeans");
    CHECK(town.wardrobe.worn(first) == Ids({Tee, Jeans}));
    CHECK(town.wardrobe.worn(second) == Ids({Tee, Jeans}));
    CHECK(town.wardrobe.worn(woman) == Ids({Blouse, Skirt}));
    test::press(buttons::circle);
    CHECK(rows::choose("Undo last change"));
    settle();
    CHECK(town.wardrobe.worn(first) == Ids({Tee, Chinos}));
    CHECK(town.wardrobe.worn(second) == Ids({Tee, Chinos}));
}

TEST(othersGetOnlyTheClothesOfThePlayer) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    const Person woman = town.meet(womanOfTheHotel, 5.0F, {Blouse, Skirt});
    town.wardrobe.wear({Cap, Tee, Jeans, Goatee, Rose});
    test::putRest(needs<Lookalike::needs>);
    Town::openLooks();
    chooseCrowd(3);
    CHECK(rows::select("Look like me"));
    test::frame();
    CHECK(test::shows(">Clothes only<"));
    test::press(buttons::cross);
    settle();
    CHECK(town.wardrobe.worn(man) == Ids({Cap, Tee, Jeans}));
    CHECK(town.wardrobe.worn(woman) == Ids({Blouse, Skirt}));
    CHECK_EQUAL(man.model(), manOfTheHotel);

    CHECK(rows::choose("Undo last change"));
    settle();
    CHECK(town.wardrobe.worn(man) == Ids({Tee, Chinos}));
}

TEST(tellsWhenTheClothesOfThePlayerFitNobody) {
    Town town;
    const Person woman = town.meet(womanOfTheHotel, 3.0F, {Blouse, Skirt});
    test::putRest(needs<Lookalike::needs>);
    Town::openLooks();
    chooseCrowd();
    CHECK(rows::choose("Look like me"));
    CHECK_EQUAL(test::game.message, "Your clothes do not fit them.");
    settle();
    CHECK(town.wardrobe.worn(woman) == Ids({Blouse, Skirt}));
}

TEST(aRandomOutfitLeavesNobodyWithoutClothes) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    const Person woman = town.meet(womanOfTheHotel, 5.0F, {Blouse, Skirt});
    Town::openLooks();
    chooseCrowd(3);
    for (int32_t i = 0; i < 10; i++) {
        CHECK(rows::choose("Random outfit"));
        settle();
        CHECK(man.clothes().isDressed());
        CHECK(woman.clothes().isDressed());
    }
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos}));
}

/* A town that has every kind of clothes that a random outfit is made of, for both. */
struct StockedTown : Town {
    static constexpr uint32_t forMen = 100;
    static constexpr uint32_t forWomen = 200;

    StockedTown() {
        constexpr ClothesSlot kinds[] = {ClothesSlot::TShirts,     ClothesSlot::TankTops, ClothesSlot::Shirts,
                                         ClothesSlot::Sweatshirts, ClothesSlot::Hoodies,  ClothesSlot::Trousers,
                                         ClothesSlot::Shorts,      ClothesSlot::Shoes,    ClothesSlot::Boots};
        uint32_t i = 0;
        for (const ClothesSlot kind : kinds) {
            wardrobe.sell(forMen + i, kind, FakeWardrobe::men);
            wardrobe.sell(forWomen + i, kind, FakeWardrobe::women);
            i++;
        }
    }

    /* Whether the player wears something that is made for the other ones. */
    [[nodiscard]] bool isMixedUp(bool isWoman) const {
        return std::ranges::any_of(wardrobe.worn(), [=](uint32_t id) {
            const bool isForWomen = id >= forWomen || id == Blouse || id == Skirt;
            return id != Goatee && isForWomen != isWoman;
        });
    }
};

TEST(aRandomOutfitFitsTheBodyOfThePlayer) {
    const Ids nothing = {Goatee}; /* which does not say whom clothes have to fit */
    for (const bool isWoman : {false, true}) {
        const Ids ofTheOther = isWoman ? Ids({StockedTown::forMen, StockedTown::forMen + 5, StockedTown::forMen + 7})
                                       : Ids({StockedTown::forWomen, StockedTown::forWomen + 5});
        StockedTown town;
        town.be(isWoman ? lucia : jason, isWoman ? femaleBody : maleBody);
        Town::openLooks();
        for (const Ids &worn : {nothing, ofTheOther}) {
            for (int32_t i = 0; i < 10; i++) {
                town.wardrobe.wear(worn);
                CHECK(rows::choose("Random outfit"));
                settle();
                CHECK(Player::current().clothes().isDressed());
                CHECK(!town.isMixedUp(isWoman));
            }
        }
    }
}

TEST(undoLeavesWhoWoreNothingAsTheyWere) {
    StockedTown town;
    town.be(lucia, femaleBody);
    town.wardrobe.wear({Goatee});
    Town::openLooks();
    CHECK(rows::choose("Random outfit"));
    settle();
    const Ids outfit = town.wardrobe.worn();
    CHECK(Player::current().clothes().isDressed());
    CHECK(rows::choose("Undo last change"));
    settle();
    CHECK(town.wardrobe.worn() == Ids({Goatee}));
    /* And an undo of that dresses them again. */
    CHECK(rows::choose("Undo last change"));
    settle();
    CHECK(town.wardrobe.worn() == outfit);
}

TEST(aRefusedPieceLeavesTheirOldOneOn) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    Town::openLooks();
    chooseCrowd();
    CHECK(othersDresser.putOn(man, {.id = Unknown, .slot = ClothesSlot::Trousers}));
    settle();
    CHECK(town.wardrobe.worn(man) == Ids({Tee, Chinos}));
    CHECK_EQUAL(test::game.message, "The game did not accept these clothes.");
}

TEST(whatTheGameDropsComesBack) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    town.wardrobe.dropWhenWorn(Jeans);
    Town::openLooks();
    chooseCrowd();
    CHECK(rows::choose("Clothes"));
    putOn("Bottoms & dresses", "Trousers", "Jeans");
    settle();
    CHECK(town.wardrobe.worn(man) == Ids({Tee, Chinos}));
}

TEST(garmentsOfOthersStayOn) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    Town::openLooks();
    chooseCrowd();
    othersDresser.clear(man, {.id = Chinos, .slot = ClothesSlot::Trousers});
    settle();
    CHECK(town.wardrobe.worn(man) == Ids({Tee, Chinos}));
    CHECK(rows::choose("Clothes"));
    CHECK(rows::choose("Tops"));
    CHECK(rows::choose("T-shirts"));
    CHECK(!test::select("None"));
    CHECK(test::choose("Plain tee")); /* the one that they wear */
    settle();
    CHECK(town.wardrobe.worn(man) == Ids({Tee, Chinos}));
}

TEST(addsAndRemovesTheirTattoos) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    town.wardrobe.wear({Tee, Chinos, Rose});
    Town::openLooks();
    chooseCrowd();
    CHECK(rows::choose("Tattoos"));
    CHECK(rows::choose("Left leg"));
    CHECK(rows::choose("Rose"));
    settle();
    CHECK(town.wardrobe.worn(man) == Ids({Tee, Chinos, Rose}));
    test::press(buttons::circle);
    CHECK(rows::choose("Remove all tattoos"));
    settle();
    CHECK(town.wardrobe.worn(man) == Ids({Tee, Chinos}));
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos, Rose}));
}

TEST(theyGetTheirOwnClothesBack) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    Town::openLooks();
    chooseCrowd();
    CHECK(rows::choose("Their own clothes"));
    CHECK_EQUAL(test::game.message, "There is nothing to give back.");
    CHECK(rows::choose("Clothes"));
    putOn("Hats, masks & glasses", "Hats", "Baseball cap");
    putOn("Tops", "Shirts", "Polo shirt");
    test::press(buttons::circle);
    CHECK(rows::choose("Their own clothes"));
    settle();
    CHECK(town.wardrobe.worn(man) == Ids({Tee, Chinos}));
}

namespace {

/* All that was saved, but for the list of what was used last. */
std::string savedChoices() {
    std::string saved = test::game.saved;
    const size_t start = saved.find("used_last=");
    if (start != std::string::npos) {
        saved.erase(start, saved.find('\n', start) - start);
    }
    return saved;
}

} // namespace

TEST(othersWearASavedOutfitOfThePlayer) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F, {Polo, Jeans});
    const Person woman = town.meet(womanOfTheHotel, 5.0F, {Blouse, Skirt});
    town.wardrobe.wear({Cap, Tee, Chinos, Rose});
    Town::openLooks();
    CHECK(rows::choose("Save the outfit I have now"));
    test::frames(5);
    test::press(test::openCombo); /* closed, so that it is saved */
    test::frame();
    const std::string saved = savedChoices();
    test::press(test::openCombo);
    test::press(buttons::circle);
    CHECK(rows::select("Who"));
    chooseCrowd(3);
    CHECK(rows::choose("My outfits"));
    CHECK(rows::choose("Outfit 1 (for men, 4 pieces)"));
    settle();
    const Ids worn = town.wardrobe.worn(man);
    CHECK(worn == Ids({Cap, Tee, Polo, Chinos}) || worn == Ids({Cap, Tee, Chinos}));
    CHECK(town.wardrobe.worn(woman) == Ids({Blouse, Skirt}));
    CHECK(town.wardrobe.worn() == Ids({Cap, Tee, Chinos, Rose}));
    test::press(test::openCombo);
    test::frame();
    CHECK_EQUAL(savedChoices(), saved);
}

TEST(theLockOfThePlayerIgnoresOthers) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    Town::openLooks();
    CHECK(rows::choose("Lock outfit"));
    settle();
    CHECK(rows::select("Who"));
    chooseCrowd();
    CHECK(rows::choose("Clothes"));
    putOn("Bottoms & dresses", "Trousers", "Jeans");
    test::frames(300);
    CHECK(town.wardrobe.worn(man) == Ids({Tee, Jeans}));
    CHECK(town.wardrobe.worn() == Ids({Tee, Chinos}));
}

TEST(nothingIsKeptForWhoIsGone) {
    Town town;
    const Person man = town.meet(manOfTheHotel, 3.0F);
    town.meet(manOfTheHotel, 6.0F);
    Town::openLooks();
    chooseCrowd(1);
    CHECK(rows::choose("Clothes"));
    putOn("Bottoms & dresses", "Trousers", "Jeans");
    const int32_t loads = town.wardrobe.loads;
    Town::leave(man);
    settle();
    CHECK(town.wardrobe.loads < loads);
}

/* --- Animations of others -------------------------------------------------------------------- */

namespace {

using Handles = std::vector<uint64_t>;
Handles busy;              /* who was told to do something, in turn */
bool isDoingThing = false; /* as the game sees it, for everybody */

void openAnimations() {
    constexpr size_t originField = 0xe8;
    constexpr uint32_t outInWorld = 0x4;
    static uintptr_t emptyGroupTable = 0;
    std::memcpy(fake::playerObject + originField, &outInWorld, sizeof outInWorld);
    test::put(menu::addresses::personGroups, &emptyGroupTable);
    test::put(menu::natives::pedDo, +[](NativeContext *context) { busy.push_back(context->args[0].u); });
    test::putRest(needs<menu::natives::pedDo, natives::pedStopTasks, nearbyNeeds, fightNeeds, friendNeeds,
                        Person::followNeeds, natives::pedAccuracy>);
    static uint8_t tasks[0x700];
    test::put(menu::addresses::personTasks, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(tasks); });
    test::put(
        menu::addresses::taskFind, +[](uintptr_t /*first*/, uintptr_t /*second*/, uint32_t kind, bool /*inBoth*/) {
            return static_cast<uintptr_t>(isDoingThing && kind == 0xa4 ? 1 : 0);
        });
    isDoingThing = false;
    busy.clear();
    test::openMenu();
    CHECK(rows::choose("Animations"));
}

void openThingsToDo(int32_t whom, int32_t howMany = 0) {
    turn("Who", whom);
    if (howMany > 0) {
        turn("Which ones", howMany);
    }
    CHECK(rows::choose("Things to do"));
}

void sitDown() {
    CHECK(rows::choose("Sitting and lying (11)"));
    CHECK(rows::choose("Sit on the ground"));
    test::press(buttons::circle);
}

Handles handlesOf(std::initializer_list<Person> people) {
    Handles handles;
    for (const Person &person : people) {
        handles.push_back(person.handle().lo);
    }
    return handles;
}

} // namespace

TEST(thePlayerDoesTheAnimationsAtFirst) {
    Town town;
    town.meet(manOfTheHotel, 3.0F);
    openAnimations();
    openThingsToDo(0);
    sitDown();
    CHECK(busy == handlesOf({Player::current()}));
}

TEST(theNearestOnesDoTheAnimations) {
    Town town;
    const Person far = town.meet(manOfTheHotel, 9.0F);
    const Person near = town.meet(womanOfTheHotel, 2.0F);
    const Person next = town.meet(manOfTheHotel, 4.0F);
    const Person farther = town.meet(manOfTheHotel, 20.0F);
    openAnimations();
    openThingsToDo(2, 1);
    sitDown();
    CHECK(busy == handlesOf({near, next, far}));
    CHECK(!isChosen(farther));

    Town::walkTo(farther, 1.0F); /* they stay the same */
    busy.clear();
    sitDown();
    CHECK(busy == handlesOf({near, next, far}));
}

TEST(onlyBodyguardsDoTheAnimations) {
    Town town;
    town.meet(manOfTheHotel, 2.0F);
    const Person guard = town.meet(manOfTheHotel, 5.0F);
    openAnimations();
    addGuard(guard);
    openThingsToDo(3, 3);
    sitDown();
    CHECK(busy == handlesOf({guard}));
    CHECK(rows::choose("Remove all bodyguards"));
}

TEST(whoeverSitsInACarDoesNoAnimations) {
    Town town;
    const Person driver = town.meet(manOfTheHotel, 2.0F);
    const Person walker = town.meet(manOfTheHotel, 5.0F);
    const Vehicle car = Street::addCar();
    Street::sit(driver, car, seats::driver);
    openAnimations();
    openThingsToDo(2);
    sitDown();
    CHECK(busy == handlesOf({walker}));

    Street::sit(walker, car, seats::driver); /* and later on neither */
    busy.clear();
    sitDown();
    CHECK(busy.empty());
    CHECK_EQUAL(test::game.message, "There is nobody on foot to do it.");
}

TEST(tellsWhatTheChosenOneDoes) {
    Town town;
    town.meet(manOfTheHotel, 2.0F);
    openAnimations();
    test::putRest(needs<menu::natives::animationProgress>);
    openThingsToDo(2);
    sitDown();
    test::press(buttons::circle);
    test::frames(2);
    CHECK(test::shows("Sit on the ground"));
    turn("Who", 2); /* around to the player, who does nothing */
    test::frames(2);
    CHECK(test::shows("Nothing"));

    turn("Who", 2);
    test::frames(2);
    CHECK(test::shows("Sit on the ground"));
    isDoingThing = true;
    test::frames(2);
    CHECK(test::shows("Sit on the ground"));
    isDoingThing = false; /* they got up */
    test::frames(2);
    CHECK(test::shows("Nothing"));
}

TEST(tellsTheNextThingWhileTheLastOneEnds) {
    Town town;
    openAnimations();
    test::putRest(needs<menu::natives::animationProgress>);
    isDoingThing = true;
    openThingsToDo(0);
    sitDown();
    test::press(buttons::circle);
    test::frames(2);
    isDoingThing = false; /* between the two */
    test::frames(2);
    CHECK(test::shows("Sit on the ground"));
    isDoingThing = true;
    test::frames(2);
    CHECK(test::shows("Sit on the ground"));
    isDoingThing = false;
    test::frames(2);
    CHECK(test::shows("Nothing"));
}

TEST(forgetsAThingThatNeverBegins) {
    Town town;
    openAnimations();
    test::putRest(needs<menu::natives::animationProgress>);
    openThingsToDo(0);
    sitDown();
    test::press(buttons::circle);
    test::frames(610);
    CHECK(test::shows("Nothing"));
}

TEST(onlyThoseWhoAreChosenGetAFace) {
    using Face = test::Recorded<menu::natives::pedFace>;
    using ClearFace = test::Recorded<menu::natives::pedClearFace>;
    Town town;
    const Person near = town.meet(manOfTheHotel, 2.0F);
    fake::MainScript::use();
    Face::use();
    ClearFace::use();
    test::putRest(needs<menu::natives::pedFaceClip, menu::natives::animationLoad, menu::natives::animationLoaded,
                        menu::natives::animationFree>);
    openAnimations();
    turn("Who", 2);
    CHECK(rows::choose("Expressions"));
    CHECK(rows::choose("Angry (7)"));
    CHECK(rows::choose("Furious"));
    test::press(buttons::circle);
    CHECK_EQUAL(Face::count, 1);
    CHECK_EQUAL(Face::args[0].u, near.handle().lo);
    CHECK(rows::choose("Normal face"));
    CHECK_EQUAL(ClearFace::count, 1);
    CHECK_EQUAL(ClearFace::args[0].u, near.handle().lo);
}

TEST(stopsOnlyThoseWhoAreChosen) {
    Town town;
    const Person near = town.meet(manOfTheHotel, 2.0F);
    town.meet(manOfTheHotel, 5.0F);
    openAnimations();
    openThingsToDo(0);
    sitDown();
    test::press(buttons::circle);
    openThingsToDo(2);
    Street::StopTasks::use();
    sitDown();
    CHECK_EQUAL(busy.size(), 2);
    CHECK_EQUAL(Street::StopTasks::count, 0); /* the player is still sitting */
    CHECK(rows::choose("Stop"));
    CHECK_EQUAL(Street::StopTasks::count, 1);
    CHECK_EQUAL(Street::StopTasks::args[0].u, near.handle().lo);

    test::press(buttons::circle);
    turn("Who", 2); /* around to the player */
    CHECK(rows::choose("Stop animation"));
    CHECK_EQUAL(Street::StopTasks::count, 2);
    CHECK_EQUAL(Street::StopTasks::args[0].u, Player::current().handle().lo);
}

TEST(stopsEverybodyWhenTheMenuIsTakenOut) {
    Town town;
    town.meet(manOfTheHotel, 2.0F);
    town.meet(manOfTheHotel, 5.0F);
    openAnimations();
    openThingsToDo(2, 1);
    sitDown();
    Street::StopTasks::use();
    test::game.host.shared->leave.isAsked = 1;
    test::frames(3);
    CHECK_EQUAL(Street::StopTasks::count, 2);
}

TEST(hidesTheAnimationsThatAreOnlyForThePlayer) {
    Town town;
    town.meet(manOfTheHotel, 2.0F);
    openAnimations();
    openThingsToDo(2);
    test::press(buttons::circle);
    for (const char *const row : {"With somebody", "Mood & walk", "Walk me to waypoint"}) {
        CHECK(!test::select(row));
    }
    CHECK(test::select("Adult"));
    turn("Who", 2); /* to the end and around to the player */
    CHECK(who::isPlayer());
    CHECK(test::select("Mood & walk"));
}

TEST(nobodyIsThereForAnAnimation) {
    Town town;
    openAnimations();
    turn("Who", 2);
    CHECK_EQUAL(test::game.message, "There is nobody near you for this.");
    CHECK(rows::select("Things to do"));
    test::press(buttons::cross);
    CHECK(!test::shows("Sitting and lying"));
}
