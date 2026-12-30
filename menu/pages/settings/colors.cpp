#include "settings/settings.hpp"

using namespace ol;

namespace {

uint32_t shownColor(const Item &item) {
    const auto part = static_cast<int32_t>(&item.pickedColor() - config.theme.colors);
    return colorOf(config.theme, static_cast<ColoredPart>(part));
}

void writeColor(TextWriter &out, const Item &item) {
    if (item.pickedColor() == noColor) {
        out.append("Theme");
    } else {
        out.append(HexColor{item.pickedColor()});
    }
}

struct PartItems {
    Item all[coloredPartCount];
};

/* A row for each part of the menu. */
constexpr PartItems partItems = [] {
    PartItems items;
    for (int32_t i = 0; i < coloredPartCount; i++) {
        items.all[i] = ColorPicker(coloredPartNames[i], config.theme.colors[i])
                           .color(shownColor)
                           .shows(writeColor)
                           .about("Square goes back to the colour of the theme");
    }
    return items;
}();

constexpr Page ownColorsPage = {.title = "Own Colours", .items = partItems.all};

constexpr Item items[] = {
    Submenu("Own colours", ownColorsPage).about("A colour of your own for each part of the menu"),
    Number("Background opacity", config.theme.backgroundOpacity, layout::backgroundOpacity, "%")
        .shows(orOfTheme)
        .about("At 100% you cannot see the game through it"),
    Choice("Title font", config.theme.titleFont, fontNames).about("For the name of the page at the top"),
    Choice("Row font", config.theme.rowFont, fontNames).foundBy("option text").about("For the rows of the menu"),
    Action("Reset colours and fonts", resetColorsAndFonts)
        .about("Everything on this page goes back to its first value; the theme stays"),
};

} // namespace

const Page colorsPage = {.title = "Colours & fonts", .items = items};
