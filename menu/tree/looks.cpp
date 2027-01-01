#include "tree/tree.hpp"

#include "adult/adult.hpp"
#include "self/borrowed_look.hpp"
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

constexpr Part modelParts[] = {
    modelRows,       Section("Only the look"), borrowedLookRows, Section("Options"),
    modelOptionRows, Section("Possess"),       possessRows,
};
Page modelPage = {.title = "Be somebody else"};

constexpr Part looksParts[] = {
    whoRows,
    randomOutfitRows,
    othersOutfitRows,
    who::forEverybody(Submenu("Clothes", clothesPage).about("Everything that the shops sell, piece by piece")),
    hairRows,
    who::forEverybody(Submenu("Face", facePage).about("Make-up, eyes, nails and the shape of the face")),
    tattooRows,
    bodyAndOutfitRows,
    savedOutfitRows,
    who::forPlayer(
        Submenu("Be somebody else", modelPage).foundBy("model ped swap").about("Play as any other person or animal")),
    who::forEverybody(Submenu("Adult", playerAdultPage).icon(icons::person)),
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
    {clothesPage, clothesParts},
    {facePage, faceParts},
    {modelPage, modelParts},
    {looksTree, looksParts},
};

} // namespace

const ArrangedPages looksPages = pages;
