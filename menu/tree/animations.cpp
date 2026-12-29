#include "tree/tree.hpp"

#include "adult/adult.hpp"
#include "animations/animations.hpp"
#include "animations/behaviour.hpp"
#include "animations/paired.hpp"
#include "bodyguard/bodyguard.hpp"

using namespace ol;

namespace {

constexpr Part animationsParts[] = {
    animationRows,      Submenu("With somebody", pairedPage),
    favouriteClipRows,  Submenu("Face & walk", facePage),
    walkToWaypointRows, Submenu("Adult", adultAnimationsPage).icon(icons::person),
    Section("Options"), clipOptionRows,
};

} // namespace

Page animationsTree = {.title = "Animations"};

namespace {

constexpr ArrangedPage pages[] = {
    {animationsTree, animationsParts},
};

} // namespace

const ArrangedPages animationsPages = pages;
