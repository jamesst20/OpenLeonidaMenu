#include "tree/tree.hpp"

#include "self/condition.hpp"
#include "self/self.hpp"
#include "weapon/weapon.hpp"

using namespace ol;

namespace {

constexpr Part healthParts[] = {
    healthRows,
    seatbeltRows,
    painSoundRows,
    Section("Food"),
    Submenu("Hunger and thirst", hungerPage),
    Submenu("Food, drinks and medicine", consumablesPage),
    Section("Body"),
    cleanBodyRows,
    Submenu("Wet, wounded, on fire", conditionPage),
    suicideRows,
};
Page healthPage = {.title = "Health & needs"};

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
    Submenu("Health & needs", healthPage),
    Submenu("Run & jump", runPage),
    Submenu("Fly & walk anywhere", flyPage),
    Submenu("Powers", powersPage),
};

} // namespace

Page playerTree = {.title = "Player"};

namespace {

constexpr ArrangedPage pages[] = {
    {healthPage, healthParts}, {runPage, runParts},       {flyPage, flyParts},
    {powersPage, powersParts}, {playerTree, playerParts},
};

} // namespace

const ArrangedPages playerPages = pages;
