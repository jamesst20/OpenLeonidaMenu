#include "tree/tree.hpp"

#include "adult/adult.hpp"
#include "self/model.hpp"
#include "self/others_dresser.hpp"
#include "self/self.hpp"
#include "self/wardrobe.hpp"
#include "who/who.hpp"

using namespace ol;

namespace {

constexpr Part clothesParts[] = {
    clothesRows,
};
Page clothesPage = {.title = "Clothes"};

constexpr Part faceParts[] = {
    faceRows,
};
Page facePage = {.title = "Face"};

constexpr Part outfitsParts[] = {
    savedOutfitRows,
};
Page outfitsPage = {.title = "My outfits"};

constexpr Part modelParts[] = {
    modelRows, Section("Options"), modelOptionRows, Section("Possess"), possessRows,
};
Page modelPage = {.title = "Be somebody else"};

constexpr Part looksParts[] = {
    whoRows,
    randomOutfitRows,
    othersOutfitRows,
    who::forEverybody(Submenu("Clothes", clothesPage)),
    hairRows,
    who::forEverybody(Submenu("Face", facePage)),
    tattooRows,
    bodyAndOutfitRows,
    who::forEverybody(Submenu("My outfits", outfitsPage)),
    who::forPlayer(Submenu("Be somebody else", modelPage)),
    who::forPlayer(Submenu("Adult", playerAdultPage).icon(icons::person)),
    who::forPlayer(Section("Options")),
    outfitOptionRows,
    resetOutfitRows,
};

} // namespace

Page looksTree = {
    .title = "Clothes & looks",
    .opened = [](const Page &page) { who::open(page, mayBeDressed); },
    .hasFixedRows = true,
};

namespace {

constexpr ArrangedPage pages[] = {
    {clothesPage, clothesParts}, {facePage, faceParts},   {outfitsPage, outfitsParts},
    {modelPage, modelParts},     {looksTree, looksParts},
};

} // namespace

const ArrangedPages looksPages = pages;
