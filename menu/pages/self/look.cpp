#include "self/self.hpp"

using namespace ol;

namespace {

bool flashing;
bool thin;
bool silent;

void setThin(const Player &player, bool on) {
    constexpr float thickness = 0.05F;
    menu::natives::pedThickness.call(player, on ? thickness : 0.0F, on);
}

/* The game switches this off again all the time. */
void keepThin(const Player &player) {
    static bool applied;
    if (thin || applied) {
        setThin(player, thin);
        applied = thin;
    }
}

void flash(const Player &player) {
    constexpr uint32_t flashFrames = 8;
    static bool isHidden;
    if (flashing ? frameNumber() % flashFrames == 0 : isHidden) {
        isHidden = !isHidden;
        player.setVisible(!isHidden);
    }
}

EntitySwitch silence(silent, [](const Entity &player, bool on) { menu::natives::pedMutePain.call(player, on); });

void frame() {
    const Player player = Player::current();
    keepThin(player);
    silence.update(player);
    flash(player);
}

constexpr Setting settings[] = {
    {"thin_body", thin, false},
    {"mute_pain", silent, false},
};

constexpr Item items[] = {
    Toggle("Flash invisibility", flashing).needs(needs<natives::entityVisible>),
    Toggle("Thin body (squeeze through gaps)", thin).needs(needs<menu::natives::pedThickness>),
    Toggle("Mute pain sounds", silent).needs(needs<menu::natives::pedMutePain>),
};

} // namespace

const Feature lookFeature = {.settings = settings, .frame = frame};

const Page lookPage = {.title = "Body, look, sound", .items = items};
