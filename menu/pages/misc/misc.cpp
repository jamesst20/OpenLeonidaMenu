#include "misc/misc.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
    Section("HUD & map"),
    Submenu("Overlay Menu", overlayPage).icon(icons::screen),
};

} // namespace

const Page miscPage = {.title = "Misc Menu", .items = items};
