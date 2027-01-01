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

constexpr Part onlyLookParts[] = {
    borrowedLookRows,
};
Page onlyLookPage = {.title = "Only the look"};

constexpr Part modelParts[] = {
    modelRows,
    Section("Options"),
    modelOptionRows,
};
Page modelPage = {.title = "Whole person or animal"};

constexpr Part possessParts[] = {
    possessRows,
};
Page possessPage = {.title = "Possess"};

constexpr Part somebodyElseParts[] = {
    Submenu("Only the look", onlyLookPage).foundBy("face skin"),
    Note("You are still Jason or Lucia, but look like somebody else."),
    Note("It stays on after you die or restart the game."),
    Note("Missions work as usual. You cannot look like an animal."),
    Submenu("Whole person or animal", modelPage).foundBy("model ped swap"),
    Note("You become anybody in the game, or an animal."),
    Note("You are yourself again after you die or load a save."),
    Note("Some missions may not work, and none as an animal."),
    Submenu("Possess", possessPage).foundBy("body"),
    Note("You take over a person or an animal near you."),
    Note("Your own body stays behind until you come back."),
    Note("If it is gone by then, load your save to get it back."),
};
Page somebodyElsePage = {.title = "Be somebody else"};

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
        Submenu("Be somebody else", somebodyElsePage).about("Another look, a whole other person, or an animal")),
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
    {clothesPage, clothesParts}, {facePage, faceParts},       {onlyLookPage, onlyLookParts},
    {modelPage, modelParts},     {possessPage, possessParts}, {somebodyElsePage, somebodyElseParts},
    {looksTree, looksParts},
};

} // namespace

const ArrangedPages looksPages = pages;
