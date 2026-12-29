#include "tree/tree.hpp"

#include "adult/adult.hpp"
#include "self/model.hpp"
#include "self/self.hpp"
#include "self/wardrobe.hpp"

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
    randomOutfitRows,
    Submenu("Clothes", clothesPage),
    hairRows,
    Submenu("Face", facePage),
    tattooRows,
    bodyAndOutfitRows,
    Submenu("My outfits", outfitsPage),
    Submenu("Be somebody else", modelPage),
    Submenu("Adult", playerAdultPage).icon(icons::person),
    Section("Options"),
    outfitOptionRows,
    resetOutfitRows,
};

} // namespace

Page looksTree = {.title = "Clothes & looks"};

namespace {

constexpr ArrangedPage pages[] = {
    {clothesPage, clothesParts}, {facePage, faceParts},   {outfitsPage, outfitsParts},
    {modelPage, modelParts},     {looksTree, looksParts},
};

} // namespace

const ArrangedPages looksPages = pages;
