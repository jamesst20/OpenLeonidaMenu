#include "self/self.hpp"

#include "wanted/wanted.hpp"

using namespace ol;

namespace {

bool invisible;
int32_t visibility; /* percent */

void hide(const Entity &player, bool on) {
    constexpr int32_t opaque = 255;
    if (on) {
        menu::natives::entitySetAlpha.call(player, opaque * visibility / 100, 0);
    } else {
        menu::natives::entityResetAlpha.call(player);
    }
}

EntitySwitch hiding(invisible, hide);

constexpr IntRange visibilityRange = {.min = 0, .max = 100, .step = 10, .initial = 0};

constexpr Setting settings[] = {
    {"invisible", invisible, false},
    {"invisible_alpha", visibility, visibilityRange},
};

constexpr const OffsetId *alphaNeeds = needs<menu::natives::entitySetAlpha, menu::natives::entityResetAlpha>;

constexpr Item items[] = {
    Toggle("Incognito mode", incognito)
        .needs(needs<incognitoNeeds>)
        .about("People and police ignore you, and you never get wanted stars"),
    Section("Invisible"),
    Toggle("Invisible", invisible)
        .needs(alphaNeeds)
        .about("Only changes how you look; use Incognito mode so that nobody notices you"),
    Number("Invisible alpha (%)", visibility, visibilityRange)
        .needs(alphaNeeds)
        .about("How much of you can still be seen: 0 is nothing"),
};

} // namespace

const Feature stealthFeature = {.settings = settings, .frame = [] { hiding.update(Player::current()); }};

const Page stealthPage = {.title = "Stealth & invisibility", .items = items};
