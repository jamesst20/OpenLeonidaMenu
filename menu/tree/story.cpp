#include "tree/tree.hpp"

#include "misc/misc.hpp"
#include "stats/stats.hpp"
#include "teleport/locations.hpp"
#include "world/world.hpp"

using namespace ol;

namespace {

constexpr Part moneyParts[] = {
    cashRows,
    Section("Bank"),
    bankRows,
};
Page moneyPage = {.title = "Money"};

constexpr Part unlockParts[] = {
    revealMapRows,
    safeCodeRows,
};
Page unlockPage = {.title = "Unlock for good"};

constexpr Part storyParts[] = {
    Submenu("Missions", missionsPage).about("Every mission, whether it is done, and where it starts"),
    Submenu("Progress", progressPage).about("How much of the game is done, and what is left to find"),
    Submenu("Money", moneyPage).about("Add or remove cash and money in the bank"),
    characterRows,
    Submenu("Unlock for good", unlockPage).about("The whole map and the codes of safes; it stays in your save"),
};

} // namespace

Page storyTree = {.title = "Story & progress"};

namespace {

constexpr ArrangedPage pages[] = {
    {moneyPage, moneyParts},
    {unlockPage, unlockParts},
    {storyTree, storyParts},
};

} // namespace

const ArrangedPages storyPages = pages;
