#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
    Choice("Menu style", config.theme.style, menuStyleNames),
    Section("Size"),
    Number("Menu scale", config.theme.scale, layout::scale, "%"),
    Number("Menu width", config.theme.width, layout::width),
    Number("Max visible options", config.theme.rows, layout::rows),
    Number("Header height", config.theme.header, layout::header),
    Number("Row height", config.theme.row, layout::row),
    Number("Corner radius", config.theme.radius, layout::radius),
    Section("Position"),
    Choice("Anchor", config.theme.anchor, anchorNames),
    Number("Horizontal offset", config.theme.offsetX, layout::offsetX),
    Number("Vertical offset", config.theme.offsetY, layout::offsetY),
    Section("Show"),
    Choice("Button hints", config.theme.hints, hintPlaceNames),
    Toggle("Header picture", config.theme.showsHeader),
    Toggle("Footer", config.theme.showsFooter),
    Toggle("Scroll bar", config.theme.showsScrollbar),
    Toggle("Icons on the rows", config.theme.showsIcons),
    Toggle("Pictures beside the menu", config.theme.showsPictures),
    Toggle("Explain the rows", config.theme.showsExplanations).about("Shows texts like this one"),
    Action("Reset layout", resetLayout),
};

} // namespace

const Page layoutPage = {.title = "Layout", .items = items};
