#include "ol/theme.hpp"

#include "core/controls.hpp"
#include "ol/input.hpp"
#include "ol/keyboard.hpp"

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
const char *const anchorNames[] = {"Right", "Centre", "Left", nullptr};
const char *const hintPlaceNames[] = {"Off", "Under menu", "Bottom of screen", nullptr};

static_assert(count(openLeftNames) == count(leftButtons) + 1, "every button needs a name");
static_assert(count(openRightNames) == count(rightButtons) + 1, "every button needs a name");

namespace {

constexpr Setting settings[] = {
    {"open_left", config.openLeft, openLeftNames, 0},
    {"open_right", config.openRight, openRightNames, 0},
    {"search_r3", config.search, true},
    {"accent", config.theme.accent, accentNames, 0},
    {"menu_scale", config.theme.scale, layout::scale},
    {"menu_width", config.theme.width, layout::width},
    {"max_options", config.theme.rows, layout::rows},
    {"header_height", config.theme.header, layout::header},
    {"row_height", config.theme.row, layout::row},
    {"corner_radius", config.theme.radius, layout::radius},
    {"anchor", config.theme.anchor, anchorNames, static_cast<int32_t>(Anchor::Right)},
    {"offset_x", config.theme.offsetX, layout::offsetX},
    {"offset_y", config.theme.offsetY, layout::offsetY},
    {"button_hints", config.theme.hints, hintPlaceNames, static_cast<int32_t>(HintPlace::UnderMenu)},
    {"show_header", config.theme.showsHeader, true},
    {"show_footer", config.theme.showsFooter, true},
    {"show_scrollbar", config.theme.showsScrollbar, true},
    {"show_icons", config.theme.showsIcons, true},
    {"show_pictures", config.theme.showsPictures, true},
};

} // namespace

const List<const Setting> baseSettings = settings;

void resetLayout() {
    config.theme = {
        .scale = layout::scale.initial,
        .width = layout::width.initial,
        .rows = layout::rows.initial,
        .header = layout::header.initial,
        .row = layout::row.initial,
        .radius = layout::radius.initial,
        .anchor = static_cast<int32_t>(Anchor::Right),
        .offsetX = layout::offsetX.initial,
        .offsetY = layout::offsetY.initial,
        .accent = config.theme.accent,
        .hints = static_cast<int32_t>(HintPlace::UnderMenu),
        .showsHeader = true,
        .showsFooter = true,
        .showsScrollbar = true,
        .showsIcons = true,
        .showsPictures = true,
    };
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
