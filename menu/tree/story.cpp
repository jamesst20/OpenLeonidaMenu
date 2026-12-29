#include "tree/tree.hpp"

#include "misc/misc.hpp"
#include "stats/stats.hpp"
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
    Submenu("Missions", missionsPage),
    Submenu("Money", moneyPage),
    characterRows,
    Submenu("Unlock for good", unlockPage),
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
