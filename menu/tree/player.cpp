#include "tree/tree.hpp"

#include "self/condition.hpp"
#include "self/self.hpp"
#include "weapon/weapon.hpp"

using namespace ol;

namespace {

constexpr Part toughnessParts[] = {
    healthRows,
    blockRows,
    seatbeltRows,
    painSoundRows,
};
Page toughnessPage = {.title = "Toughness"};

constexpr Part bodyParts[] = {
    cleanBodyRows,
    Submenu("Wet, wounded, on fire", conditionPage).about("How wet, dirty and wounded you look"),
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
    Submenu("Toughness", toughnessPage).about("Infinite health, stamina, focus and breath, and dodging"),
    Submenu("Body condition", bodyPage).about("Health, dirt, sweat, wounds and fire"),
    Submenu("Hunger and tiredness", hungerPage).about("How full and how rested you are"),
    Submenu("Food, drinks and medicine", consumablesPage).about("Everything to eat, drink and take, for free"),
    Submenu("Run & jump", runPage).about("Faster, higher, and how you walk"),
    Submenu("Fly & walk anywhere", flyPage).about("Fly, glide, go through walls and walk on water"),
    Submenu("Powers", powersPage).about("Smash, a forcefield, floating vehicles and more"),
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
