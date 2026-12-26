#include "misc/misc.hpp"

#include "misc/frame_rate.hpp"
#include "radio/radio_page.hpp"

#include "world/secrets.hpp"

using namespace ol;

namespace {

void writeLimit(TextWriter &out) {
    out.append(frameRateLimit(), " FPS");
}

constexpr Item items[] = {
    Section("Picture"),
    Toggle("60 FPS", sixtyFps)
        .icon(icons::bolt)
        .about("Takes away the limit of 30. Busy places still drop below 60.")
        .needs(needs<frameRateNeeds>),
    Info("Limit of the game now", writeLimit).needs(needs<frameRateNeeds>),
    Section("HUD & map"),
    Submenu("Overlay Menu", overlayPage).icon(icons::screen),
    Submenu("Doors, safes and map", secretsPage).icon(icons::lock),
    Section("Sound"),
    Submenu("Radio", radioPage).icon(icons::disc),
};

} // namespace

const Page miscPage = {.title = "Misc Menu", .items = items};
