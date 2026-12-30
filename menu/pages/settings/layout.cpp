#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
    Choice("Menu style", config.theme.style, menuStyleNames)
        .about("Categories shows the main pages on the left and their rows beside them"),
    Section("Size"),
    Number("Menu size", config.theme.scale, layout::scale, "%")
        .foundBy("scale")
        .about("Makes the whole menu bigger or smaller"),
    Number("Menu width", config.theme.width, layout::width).about("Wider leaves more room for long names"),
    Number("Rows on the screen", config.theme.rows, layout::rows)
        .foundBy("max options")
        .about("The most at the same time; longer pages scroll"),
    Number("Header height", config.theme.header, layout::header)
        .shows(orOfTheme)
        .about("Of the picture at the top of the menu"),
    Number("Row height", config.theme.row, layout::row)
        .shows(orOfTheme)
        .about("Higher rows are easier to read from far away"),
    Number("Round corners", config.theme.radius, layout::radius)
        .foundBy("radius")
        .shows(orOfTheme)
        .about("How round the corners of the menu are; 0 is sharp"),
    Number("Border", config.theme.border, layout::border)
        .shows(orOfTheme)
        .foundBy("edge frame")
        .about("How thick the edge around the menu is; 0 is none"),
    Number("Inner lines", config.theme.innerLines, layout::border)
        .shows(orOfTheme)
        .foundBy("border")
        .about("Under the header and above the button hints; 0 is none"),
    Section("Position"),
    Choice("Side of the screen", config.theme.anchor, anchorNames).foundBy("anchor").about("Where the menu is"),
    Number("Move left or right", config.theme.offsetX, layout::offsetX)
        .foundBy("horizontal offset")
        .about("How far the menu is from its usual place"),
    Number("Move up or down", config.theme.offsetY, layout::offsetY)
        .foundBy("vertical offset")
        .about("How far the menu is from its usual place"),
    Section("Show"),
    Choice("Button hints", config.theme.hints, hintPlaceNames).about("Shows what the buttons do"),
    Toggle("Header picture", config.theme.showsHeader).about("The picture at the top of the menu"),
    Toggle("Scroll bar", config.theme.showsScrollbar).about("Shows where you are on a long page"),
    Toggle("Icons on the rows", config.theme.showsIcons).about("The small pictures at the start of a row"),
    Toggle("Pictures beside the menu", config.theme.showsPictures).about("Of vehicles, weapons and clothes in lists"),
    Toggle("Explain the rows", config.theme.showsExplanations).about("Shows texts like this one"),
    Toggle("Smooth movement", config.theme.movesSmoothly).about("The selection, pages and switches glide into place"),
    Action("Reset layout", resetLayout).about("Everything on this page goes back to its first value"),
};

} // namespace

const Page layoutPage = {.title = "Layout", .items = items};
