#include "tree/tree.hpp"

#include "adult/adult.hpp"
#include "animations/animations.hpp"
#include "animations/behaviour.hpp"
#include "animations/paired.hpp"
#include "bodyguard/bodyguard.hpp"

using namespace ol;

namespace {

constexpr Part animationsParts[] = {
    animationRows,      Submenu("With somebody", pairedPage).about("Moves for two: you and the nearest person"),
    favouriteClipRows,  Submenu("Face & walk", facePage).about("The mood on your face, and how you walk"),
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
