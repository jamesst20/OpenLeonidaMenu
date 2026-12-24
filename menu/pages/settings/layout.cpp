#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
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
    Action("Reset layout", resetLayout),
};

} // namespace

const Page layoutPage = {.title = "Layout", .items = items};
