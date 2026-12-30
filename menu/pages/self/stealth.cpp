#include "self/self.hpp"

#include "common/entity_data.hpp"
#include "common/lowest_is.hpp"
#include "wanted/wanted.hpp"

using namespace ol;

namespace {

bool invisible;
int32_t visibility; /* percent */
int32_t stepNoise;  /* percent */

void hide(const Entity &player, bool on) {
    constexpr int32_t opaque = 255;
    if (on) {
        menu::natives::entitySetAlpha.call(player, opaque * visibility / 100, 0);
    } else {
        menu::natives::entityResetAlpha.call(player);
    }
}

EntitySwitch hiding(invisible, hide);

constexpr IntRange noiseRange = {.min = 0, .max = 100, .step = 10, .initial = 100};

/* The game lets this grow back by itself, by about 2 % every frame and from at most one metre. In a vehicle it is the
 * noise of the vehicle. */
void quietenSteps(const Player &player) {
    const uintptr_t presence =
        stepNoise < noiseRange.max && !player.vehicle() ? dataOf(player, menu::addresses::pedPresence) : 0;
    if (!presence) {
        return;
    }
    const uintptr_t heard = presence + menu::values::presenceHeard.get();
    const auto noise = memory::read<float>(presence + menu::values::presenceNoise.get());
    const float limit = noise * static_cast<float>(stepNoise) / static_cast<float>(noiseRange.max);
    if (memory::read<float>(heard) > limit) {
        memory::write<float>(heard, limit);
    }
}

constexpr IntRange visibilityRange = {.min = 0, .max = 100, .step = 10, .initial = 0};

constexpr Setting settings[] = {
    {"invisible", invisible, false},
    {"invisible_alpha", visibility, visibilityRange},
    {"step_noise", stepNoise, noiseRange},
};

constexpr const OffsetId *alphaNeeds = needs<menu::natives::entitySetAlpha, menu::natives::entityResetAlpha>;

constexpr Item invisibleItems[] = {
    Toggle("Incognito mode", incognito)
        .needs(needs<incognitoNeeds>)
        .about("People and police ignore you, and you never get wanted stars"),
    Toggle("Invisible", invisible)
        .needs(alphaNeeds)
        .about("Only changes how you look; use Incognito mode so that nobody notices you"),
    Number("How visible", visibility, visibilityRange, "%")
        .foundBy("alpha invisibility transparent")
        .partOf(invisible)
        .needs(alphaNeeds)
        .about("How much of you can still be seen; 0% is nothing"),
};

constexpr Item stepNoiseItems[] = {
    Number("Noise of my steps", stepNoise, noiseRange, "%")
        .shows(percentOfNormal)
        .needs(needs<addresses::entityObject, menu::addresses::pedPresence, menu::values::presenceHeard,
                     menu::values::presenceNoise>)
        .about("How far away others hear you walk and run; 100% is normal, 0% next to nothing"),
};

} // namespace

const Feature stealthFeature = {
    .settings = settings,
    .frame =
        [] {
            const Player player = Player::current();
            hiding.update(player);
            quietenSteps(player);
        },
};

const Rows invisibleRows = invisibleItems;
const Rows stepNoiseRows = stepNoiseItems;
