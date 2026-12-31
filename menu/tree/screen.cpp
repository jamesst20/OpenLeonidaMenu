#include "tree/tree.hpp"

#include "misc/colours.hpp"
#include "misc/misc.hpp"
#include "self/self.hpp"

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
    Submenu("Colours", coloursPage).about("Another look for the whole picture, such as black and white"),
    Section("Switch off"),
    cleanPictureRows,
};
Page picturePage = {.title = "Picture"};

constexpr Part effectsParts[] = {
    screenEffectRows,
    Section("Your character"),
    invisibleRows,
    flashInvisibleRows,
};
Page effectsPage = {.title = "Screen effects"};

constexpr Part screenParts[] = {
    Submenu("Camera", cameraPage).about("Free camera, first person, field of view and shaking"),
    Submenu("HUD & map", hudPage).about("What the game shows on the screen, and its minimap"),
    Submenu("Numbers on the screen", overlayPage).about("Frame rate, temperatures and the police"),
    Submenu("ESP", espPage).about("Marks people, animals and vehicles, also behind walls"),
    Submenu("Picture", picturePage).about("Brightness, colours and sharpness, and effects to switch off"),
    Submenu("Screen effects", effectsPage).about("Night vision, wireframe, drunk, invisible and more"),
    Submenu("Radio & my music", radioPage).about("Stations, their songs, and your own ones"),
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
