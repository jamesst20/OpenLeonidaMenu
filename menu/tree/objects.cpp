#include "tree/tree.hpp"

#include "misc/misc.hpp"
#include "misc/nearby_pages.hpp"
#include "particles/particles.hpp"
#include "spooner/around.hpp"
#include "spooner/spooner.hpp"

using namespace ol;

namespace {

constexpr Part particlesParts[] = {
    particleRows,
    Section("More"),
    moreParticleRows,
};
Page particlesPage = {.title = "Particles"};

constexpr Part objectsParts[] = {
    spawnObjectRows,
    Submenu("Objects near me", nearbyObjectsPage).about("Move them, freeze them, blow them up and more"),
    Submenu("Copy or remove objects", aroundPage)
        .about("Lists what stands within 40 m; go there, copy it or remove it"),
    Submenu("What I look at", inspectorPage).about("Tells what it is, and lets you copy, freeze or remove it"),
    Submenu("Particles", particlesPage).about("Fire, smoke, sparks and other effects on you or your vehicle"),
    Section("What I added"),
    spawnedThingRows,
};

} // namespace

Page objectsTree = {.title = "Objects & effects"};

namespace {

constexpr ArrangedPage pages[] = {
    {particlesPage, particlesParts},
    {objectsTree, objectsParts},
};

} // namespace

const ArrangedPages objectsPages = pages;
