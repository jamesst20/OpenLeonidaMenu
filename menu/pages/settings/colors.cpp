#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr IntRange channelRange = {.min = 0, .max = 255, .step = 5, .initial = 0};

int32_t part; /* index into coloredPartNames */
int32_t red;
int32_t green;
int32_t blue;

uint32_t currentColor() {
    return colorOf(config.theme, static_cast<ColoredPart>(part));
}

/* The sliders follow the color that the part has now. */
void readColor() {
    const uint32_t color = currentColor();
    red = static_cast<int32_t>((color >> 16U) & 0xFFU);
    green = static_cast<int32_t>((color >> 8U) & 0xFFU);
    blue = static_cast<int32_t>(color & 0xFFU);
}

void writeColor(const Item & /*item*/) {
    config.theme.colors[part] =
        rgb(static_cast<uint32_t>(red), static_cast<uint32_t>(green), static_cast<uint32_t>(blue));
}

constexpr Item colorItems[] = {
    Choice("Part", part, coloredPartNames)
        .onChange([](const Item & /*item*/) { readColor(); })
        .about("The part of the menu that you give a colour"),
    Number("Red", red, channelRange).onChange(writeColor).about("From 0 for none to 255 for the most"),
    Number("Green", green, channelRange).onChange(writeColor).about("From 0 for none to 255 for the most"),
    Number("Blue", blue, channelRange).onChange(writeColor).about("From 0 for none to 255 for the most"),
    Info("Colour",
         [](TextWriter &out) {
             const uint32_t own = config.theme.colors[part];
             if (own == noColor) {
                 out.append("of the theme");
             } else {
                 out.append(HexColor{own});
             }
         })
        .color([](const Item & /*item*/) { return currentColor(); })
        .about("The colour that this part has now"),
    Action("Use the colour of the theme",
           [] {
               config.theme.colors[part] = noColor;
               readColor();
           })
        .about("This part follows the theme again"),
};

constexpr Page ownColorsPage = {
    .title = "Own Colours",
    .items = colorItems,
    .opened = [](const Page & /*page*/) { readColor(); },
};

constexpr Item items[] = {
    Submenu("Own colours", ownColorsPage).about("A colour of your own for each part of the menu"),
    Number("Bar opacity", config.theme.barOpacity, layout::barOpacity, "%")
        .about("The bars of the menu; at 100% you cannot see the game through them"),
    Number("Background opacity", config.theme.backgroundOpacity, layout::backgroundOpacity, "%")
        .about("At 100% you cannot see the game through it"),
    Choice("Title font", config.theme.titleFont, fontNames).about("For the name of the page at the top"),
    Choice("Row font", config.theme.rowFont, fontNames).foundBy("option text").about("For the rows of the menu"),
    Action("Reset colours and fonts", resetColorsAndFonts)
        .about("Everything on this page goes back to its first value; the theme stays"),
};

} // namespace

const Page colorsPage = {.title = "Colours & fonts", .items = items};
