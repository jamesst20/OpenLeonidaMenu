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
    Choice("Part", part, coloredPartNames).onChange([](const Item & /*item*/) { readColor(); }),
    Number("Red", red, channelRange).onChange(writeColor),
    Number("Green", green, channelRange).onChange(writeColor),
    Number("Blue", blue, channelRange).onChange(writeColor),
    Info("Colour",
         [](TextWriter &out) {
             const uint32_t own = config.theme.colors[part];
             if (own == noColor) {
                 out.append("of the theme");
             } else {
                 out.append(HexColor{own});
             }
         })
        .color([](const Item & /*item*/) { return currentColor(); }),
    Action("Use the colour of the theme",
           [] {
               config.theme.colors[part] = noColor;
               readColor();
           }),
};

constexpr Page ownColorsPage = {
    .title = "Own Colours",
    .items = colorItems,
    .opened = [](const Page & /*page*/) { readColor(); },
};

constexpr Item items[] = {
    Submenu("Own colours", ownColorsPage).about("A colour of your own for each part of the menu"),
    Number("Bar opacity", config.theme.barOpacity, layout::barOpacity, "%")
        .about("At 100 % you cannot see the game through it"),
    Number("Background opacity", config.theme.backgroundOpacity, layout::backgroundOpacity, "%")
        .about("At 100 % you cannot see the game through it"),
    Choice("Title font", config.theme.titleFont, fontNames),
    Choice("Option font", config.theme.rowFont, fontNames),
    Action("Reset colours and fonts", resetColorsAndFonts),
};

} // namespace

const Page colorsPage = {.title = "Colours & Fonts", .items = items};
