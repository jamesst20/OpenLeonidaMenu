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
    Submenu("Objects near me", nearbyObjectsPage),
    Submenu("Copy an object from here", aroundPage)
        .about("Shows what stands within 40 m; go there, copy it or delete it"),
    Submenu("What I look at", inspectorPage),
    Submenu("Particles", particlesPage),
    Section("What I spawned"),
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
