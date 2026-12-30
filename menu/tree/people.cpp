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
    Submenu("Guns & clothes", guardLooksPage).about("What your bodyguards carry and wear"),
    Submenu("Remove guards", removeGuardsPage).foundBy("delete dismiss").about("One of them, or all at once"),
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
    Submenu("Choose who", pedsPage).foundBy("spawn peds").about("Every character and animal of the game, by group"),
    animalRows,
};
Page spawnPeoplePage = {.title = "Add people & animals"};

constexpr Part peopleParts[] = {
    Submenu("Bodyguards", bodyguardsPage).foundBy("spawn").about("People who follow you and fight for you"),
    Submenu("Convoy & chauffeur", convoyPage)
        .foundBy("cars")
        .about("Guards who drive behind you, and somebody who drives you"),
    Submenu("Company & pets", companyPage).about("Clones of you, passengers and a dog"),
    Submenu("Enemies", enemiesPage).about("Send attackers after yourself, or post a sentry"),
    Submenu("People near me", nearbyPeoplePage)
        .foundBy("nearby peds npcs")
        .icon(icons::people)
        .about("Tell them what to do, arm them, freeze them and more"),
    Submenu("Add people & animals", spawnPeoplePage)
        .foundBy("spawn peds")
        .about("Put anybody next to you, or let animals fall from the sky"),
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
