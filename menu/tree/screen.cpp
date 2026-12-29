#include "tree/tree.hpp"

#include "misc/colours.hpp"
#include "misc/misc.hpp"

using namespace ol;

namespace {

constexpr Part cameraParts[] = {
    cameraRows, Section("My view"), myViewRows, Section("Shake"), shakeRows,
};
Page cameraPage = {.title = "Camera"};

constexpr Part hudParts[] = {
    hudRows,
    mapRows,
};
Page hudPage = {.title = "HUD & map"};

constexpr Part pictureParts[] = {
    pictureRows,
    Submenu("Colours", coloursPage),
    Section("Switch off"),
    cleanPictureRows,
};
Page picturePage = {.title = "Picture"};

constexpr Part effectsParts[] = {
    screenEffectRows,
};
Page effectsPage = {.title = "Screen effects"};

constexpr Part screenParts[] = {
    Submenu("Camera", cameraPage),
    Submenu("HUD & map", hudPage),
    Submenu("Numbers on the screen", overlayPage),
    Submenu("ESP (see everybody)", espPage),
    Submenu("Picture", picturePage),
    Submenu("Screen effects", effectsPage),
    Submenu("Radio & my music", radioPage),
};

} // namespace

Page screenTree = {.title = "Screen & sound"};

namespace {

constexpr ArrangedPage pages[] = {
    {cameraPage, cameraParts},   {hudPage, hudParts},       {picturePage, pictureParts},
    {effectsPage, effectsParts}, {screenTree, screenParts},
};

} // namespace

const ArrangedPages screenPages = pages;
