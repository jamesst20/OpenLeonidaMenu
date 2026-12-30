#include "tree/tree.hpp"

#include "self/condition.hpp"
#include "self/self.hpp"
#include "weapon/weapon.hpp"

using namespace ol;

namespace {

constexpr Part toughnessParts[] = {
    healthRows,
    seatbeltRows,
    painSoundRows,
};
Page toughnessPage = {.title = "Toughness"};

constexpr Part bodyParts[] = {
    cleanBodyRows,
    Submenu("Wet, wounded, on fire", conditionPage),
    suicideRows,
};
Page bodyPage = {.title = "Body condition"};

constexpr Part runParts[] = {
    runJumpRows,
    swimFallRows,
    walkStyleRows,
};
Page runPage = {.title = "Run & jump"};

constexpr Part flyParts[] = {
    flyRows,
    glideRows,
    parachuteRows,
    Section("Through walls"),
    noClipRows,
    thinBodyRows,
    Section("On and under water"),
    walkOnWaterRows,
};
Page flyPage = {.title = "Fly & walk anywhere"};

constexpr Part powersParts[] = {
    powerRows, floatingCarRows, explodeMyselfRows, Section("Forcefield"), forcefieldRows,
};
Page powersPage = {.title = "Powers"};

constexpr Part playerParts[] = {
    healRows,
    Submenu("Toughness", toughnessPage),
    Submenu("Body condition", bodyPage),
    Submenu("Hunger and tiredness", hungerPage),
    Submenu("Food, drinks and medicine", consumablesPage),
    Submenu("Run & jump", runPage),
    Submenu("Fly & walk anywhere", flyPage),
    Submenu("Powers", powersPage),
};

} // namespace

Page playerTree = {.title = "Player"};

namespace {

constexpr ArrangedPage pages[] = {
    {toughnessPage, toughnessParts}, {bodyPage, bodyParts},     {runPage, runParts}, {flyPage, flyParts},
    {powersPage, powersParts},       {playerTree, playerParts},
};

} // namespace

const ArrangedPages playerPages = pages;
