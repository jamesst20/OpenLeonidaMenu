#include "tree/tree.hpp"

#include "adult/adult.hpp"
#include "animations/animations.hpp"
#include "animations/behaviour.hpp"
#include "animations/expressions.hpp"
#include "animations/paired.hpp"
#include "animations/people.hpp"
#include "bodyguard/bodyguard.hpp"
#include "who/who.hpp"

using namespace ol;

namespace {

constexpr Part animationsParts[] = {
    whoRows,
    animationRows,
    who::forEverybody(Submenu("Expressions", expressionsPage).about("What the face shows, also during an animation")),
    who::forPlayer(Submenu("With somebody", pairedPage).about("Moves for two: you and the nearest person")),
    favouriteClipRows,
    who::forPlayer(Submenu("Mood & walk", facePage).foundBy("face").about("How you feel, and how you walk")),
    walkToWaypointRows,
    who::forEverybody(Submenu("Adult", adultAnimationsPage).icon(icons::person)),
    Section("Options"),
    clipOptionRows,
};

} // namespace

Page animationsTree = {
    .title = "Animations",
    .opened = [](const Page &page) { who::open(page, animated::mayPlay); },
    .hasFixedRows = true,
};

namespace {

constexpr ArrangedPage pages[] = {
    {animationsTree, animationsParts},
};

} // namespace

const ArrangedPages animationsPages = pages;
