#include "check.hpp"
#include "fake_natives.hpp"
#include "fake_texts.hpp"

#include "common/catalog_name.hpp"
#include "common/people.hpp"

using namespace ol;

TEST(animalsHaveTheNamesOfTheGuide) {
    test::start();
    test::FakeTexts texts;
    const uint32_t key = textKeyOf("discoverable_name_dog_americanfoxhound");
    texts.groups[test::FakeTexts::groupOf(key)].put(3, key, texts.plain);

    const CatalogEntry foxhound = {.id = hashOf("crm_dog_foxhoundamerican_m_00")};
    CHECK_EQUAL(guideNameOf(foxhound), "Buffalo (2007)");
    CHECK_EQUAL(nameIn(peopleGroups, foxhound.id), "American Foxhound");

    CHECK(!guideNameOf({.id = hashOf("crm_cat_feral_m_00")}));
    CHECK(!guideNameOf({.id = hashOf("player_story000_00")}));
}

TEST(theGroupsOfPeopleAreInTheirPlaces) {
    CHECK_EQUAL(peopleGroups.size(), peopleGroup::firstAnimals + peopleGroup::animals);
    CHECK_EQUAL(peopleGroups[peopleGroup::gangs].name, "Gangs");
    CHECK_EQUAL(peopleGroups[peopleGroup::men].name, "Pedestrians: Men");
    CHECK_EQUAL(peopleGroups[peopleGroup::firstAnimals].name, "Animals: Dogs");
}
