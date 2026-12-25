#include "ol/theme.hpp"

#include "core/controls.hpp"
#include "ol/input.hpp"
#include "ol/keyboard.hpp"
#include "ol/overlay.hpp"

namespace ol {

namespace {

/* A button the menu can be opened with. */
struct OpenButton {
    uint32_t button;
    const char *help; /* the game's icon for it, in help texts */
};

/* In the order of openLeftNames and openRightNames. */
constexpr OpenButton leftButtons[] = {
    {.button = buttons::padRight, .help = "~INPUT_SCRIPT_PAD_RIGHT~"},
    {.button = buttons::padLeft, .help = "~INPUT_SCRIPT_PAD_LEFT~"},
    {.button = buttons::padUp, .help = "~INPUT_SCRIPT_PAD_UP~"},
    {.button = buttons::padDown, .help = "~INPUT_SCRIPT_PAD_DOWN~"},
    {.button = buttons::l1, .help = "~INPUT_SCRIPT_LB~"},
    {.button = buttons::l2, .help = "~INPUT_SCRIPT_LT~"},
    {.button = buttons::l3, .help = "~INPUT_SCRIPT_LS~"},
};

constexpr OpenButton rightButtons[] = {
    {.button = buttons::r3, .help = "~INPUT_SCRIPT_RS~"},
    {.button = buttons::r1, .help = "~INPUT_SCRIPT_RB~"},
    {.button = buttons::r2, .help = "~INPUT_SCRIPT_RT~"},
    {.button = buttons::square, .help = "~INPUT_SCRIPT_RLEFT~"},
    {.button = buttons::triangle, .help = "~INPUT_SCRIPT_RUP~"},
};

} // namespace

Config config;

const char *const openLeftNames[] = {
    "D-pad Right", "D-pad Left", "D-pad Up", "D-pad Down", "L1", "L2", "L3", nullptr,
};
const char *const openRightNames[] = {"R3", "R1", "R2", "Square", "Triangle", nullptr};
const char *const menuStyleNames[] = {"Classic", "Categories", nullptr};
const char *const anchorNames[] = {"Right", "Centre", "Left", nullptr};
const char *const hintPlaceNames[] = {"Off", "Under menu", "Bottom of screen", nullptr};
const char *const coloredPartNames[] = {
    "Title bar, left",
    "Title bar, right",
    "Selected row, left",
    "Selected row, right",
    "Controls, left",
    "Controls, right",
    "Background",
    "Titles",
    "Headings",
    "Options",
    "Values",
    "Icons",
    nullptr,
};
const char *const fontNames[] = {
    "Condensed", "Regular", "Bold", "Sans", "Sans bold", "Book", "Machine", "Headline", "Handwriting", nullptr,
};

static_assert(count(coloredPartNames) == coloredPartCount + 1, "every part needs a name");
static_assert(count(fontNames) == static_cast<int32_t>(TextFont::Handwriting) + 2, "every font needs a name");
static_assert(count(openLeftNames) == count(leftButtons) + 1, "every button needs a name");
static_assert(count(openRightNames) == count(rightButtons) + 1, "every button needs a name");

namespace {

constexpr Setting settings[] = {
    {"open_left", config.openLeft, openLeftNames, 0},
    {"open_right", config.openRight, openRightNames, 0},
    {"search_r3", config.search, true},
    {"accent", config.theme.accent, accentNames, 0},
    {"menu_style", config.theme.style, menuStyleNames, 0},
    {"menu_scale", config.theme.scale, layout::scale},
    {"menu_width", config.theme.width, layout::width},
    {"max_options", config.theme.rows, layout::rows},
    {"header_height", config.theme.header, layout::header},
    {"row_height", config.theme.row, layout::row},
    {"corner_radius", config.theme.radius, layout::radius},
    {"anchor", config.theme.anchor, anchorNames, static_cast<int32_t>(Anchor::Right)},
    {"offset_x", config.theme.offsetX, layout::offsetX},
    {"offset_y", config.theme.offsetY, layout::offsetY},
    {"color_title_left", config.theme.colors[0]},
    {"color_title_right", config.theme.colors[1]},
    {"color_selection_left", config.theme.colors[2]},
    {"color_selection_right", config.theme.colors[3]},
    {"color_controls_left", config.theme.colors[4]},
    {"color_controls_right", config.theme.colors[5]},
    {"color_background", config.theme.colors[6]},
    {"color_titles", config.theme.colors[7]},
    {"color_headings", config.theme.colors[8]},
    {"color_options", config.theme.colors[9]},
    {"color_values", config.theme.colors[10]},
    {"color_icons", config.theme.colors[11]},
    {"bar_opacity", config.theme.barOpacity, layout::barOpacity},
    {"background_opacity", config.theme.backgroundOpacity, layout::backgroundOpacity},
    {"title_font", config.theme.titleFont, fontNames, 0},
    {"option_font", config.theme.rowFont, fontNames, 0},
    {"button_hints", config.theme.hints, hintPlaceNames, static_cast<int32_t>(HintPlace::UnderMenu)},
    {"show_header", config.theme.showsHeader, true},
    {"show_footer", config.theme.showsFooter, true},
    {"show_scrollbar", config.theme.showsScrollbar, true},
    {"show_icons", config.theme.showsIcons, true},
    {"show_pictures", config.theme.showsPictures, true},
    {"show_explanations", config.theme.showsExplanations, true},
};

} // namespace

const List<const Setting> baseSettings = settings;

void resetLayout() {
    Theme &theme = config.theme;
    theme.style = static_cast<int32_t>(MenuStyle::Classic);
    theme.scale = layout::scale.initial;
    theme.width = layout::width.initial;
    theme.rows = layout::rows.initial;
    theme.header = layout::header.initial;
    theme.row = layout::row.initial;
    theme.radius = layout::radius.initial;
    theme.anchor = static_cast<int32_t>(Anchor::Right);
    theme.offsetX = layout::offsetX.initial;
    theme.offsetY = layout::offsetY.initial;
    theme.hints = static_cast<int32_t>(HintPlace::UnderMenu);
    theme.showsHeader = true;
    theme.showsFooter = true;
    theme.showsScrollbar = true;
    theme.showsIcons = true;
    theme.showsPictures = true;
    theme.showsExplanations = true;
}

void resetColorsAndFonts() {
    for (uint32_t &color : config.theme.colors) {
        color = noColor;
    }
    config.theme.barOpacity = layout::barOpacity.initial;
    config.theme.backgroundOpacity = layout::backgroundOpacity.initial;
    config.theme.titleFont = static_cast<int32_t>(TextFont::Condensed);
    config.theme.rowFont = static_cast<int32_t>(TextFont::Condensed);
}

uint32_t colorOf(const Theme &theme, ColoredPart part) {
    constexpr uint32_t white = 0xFFFFFF;
    const uint32_t own = theme.colors[static_cast<int32_t>(part)];
    if (own != noColor) {
        return own;
    }
    const Accent &accent = accents[theme.accent];
    switch (part) {
    case ColoredPart::TitleBarLeft:
    case ColoredPart::SelectionLeft:
    case ColoredPart::ControlsLeft:
        return accent.left;
    case ColoredPart::TitleBarRight:
    case ColoredPart::SelectionRight:
    case ColoredPart::ControlsRight:
        return accent.right;
    case ColoredPart::Background:
        return accent.background;
    case ColoredPart::Icons:
        return white;
    default:
        return accent.text;
    }
}

uint32_t searchButton() {
    return config.search && areKnown(needs<typingNeeds>) ? buttons::r3 : 0;
}

uint32_t openComboButtons() {
    return leftButtons[config.openLeft].button | rightButtons[config.openRight].button;
}

void writeOpenComboHelp(TextWriter &out) {
    out.append(rightButtons[config.openRight].help, " + ", leftButtons[config.openLeft].help);
}

} // namespace ol
