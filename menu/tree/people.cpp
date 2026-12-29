#include "tree/tree.hpp"

#include "adult/adult.hpp"
#include "bodyguard/bodyguard.hpp"
#include "misc/nearby_pages.hpp"
#include "self/self.hpp"
#include "spooner/peds.hpp"

using namespace ol;

namespace {

constexpr Part guardLooksParts[] = {
    guardWeaponRows,
    guardLookRows,
    Submenu("Adult", bodyguardAdultPage).icon(icons::person),
};
Page guardLooksPage = {.title = "Guns & clothes", .opened = listOutfits, .hasFixedRows = true};

constexpr Part removeGuardsParts[] = {
    removeGuardRows,
};
Page removeGuardsPage = {.title = "Remove guards"};

constexpr Part bodyguardsParts[] = {
    spawnGuardRows,
    Section("How they behave"),
    guardBehaviourRows,
    Section("More"),
    Submenu("Guns & clothes", guardLooksPage),
    Submenu("Remove guards", removeGuardsPage),
    reviveRows,
};
Page bodyguardsPage = {.title = "Bodyguards"};

constexpr Part convoyParts[] = {
    convoyRows,
    guardsInMyCarRows,
    Section("Chauffeur"),
    chauffeurRows,
};
Page convoyPage = {.title = "Convoy & chauffeur"};

constexpr Part companyParts[] = {
    cloneOfMeRows, cloneMyselfRows, deleteCloneRows, Section("Passengers"), passengerRows, Section("Pet"), petRows,
};
Page companyPage = {.title = "Company & pets"};

constexpr Part enemiesParts[] = {
    enemyRows,
};
Page enemiesPage = {.title = "Enemies"};

constexpr Part spawnPeopleParts[] = {
    Submenu("Spawn peds & animals", pedsPage),
    animalRows,
};
Page spawnPeoplePage = {.title = "Spawn people & animals"};

constexpr Part peopleParts[] = {
    Submenu("Bodyguards", bodyguardsPage),
    Submenu("Convoy & chauffeur", convoyPage),
    Submenu("Company & pets", companyPage),
    Submenu("Enemies", enemiesPage),
    Submenu("People near me", nearbyPeoplePage).icon(icons::people),
    Submenu("Spawn people & animals", spawnPeoplePage),
    Section("Everybody"),
    followerRows,
    spawnedPedRows,
};

} // namespace

Page peopleTree = {.title = "People"};

namespace {

constexpr ArrangedPage pages[] = {
    {guardLooksPage, guardLooksParts},   {removeGuardsPage, removeGuardsParts},
    {bodyguardsPage, bodyguardsParts},   {convoyPage, convoyParts},
    {companyPage, companyParts},         {enemiesPage, enemiesParts},
    {spawnPeoplePage, spawnPeopleParts}, {peopleTree, peopleParts},
};

} // namespace

const ArrangedPages peoplePages = pages;
