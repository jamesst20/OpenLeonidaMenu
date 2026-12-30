#include "self/self.hpp"

#include "particles/particles.hpp"

using namespace ol;

namespace {

bool positionFrozen;
int32_t swimSpeed;
bool seatbelt;
int32_t explosion;
int32_t aura;
int32_t auraRange;
uint32_t ownAuraColor;

constexpr const char *swimNames[] = {"Off", "x2", "x3", "x4", nullptr};

/* --- Light ----------------------------------------------------------------------------------- */

constexpr const char *auraNames[] = {
    "Off", "White", "Red", "Green", "Blue", "Purple", "Rainbow", "Police", "Flickering", "Own colour", nullptr,
};
constexpr Channels auraColors[] = {
    {.red = 255, .green = 255, .blue = 255}, {.red = 255, .green = 40, .blue = 40},
    {.red = 40, .green = 255, .blue = 40},   {.red = 60, .green = 90, .blue = 255},
    {.red = 180, .green = 60, .blue = 255},
};
constexpr int32_t rainbowAura = 6;
constexpr int32_t policeAura = 7;
constexpr int32_t flickeringAura = 8;
constexpr int32_t ownAura = 9;
static_assert(count(auraNames) == ownAura + 2, "one name for each, and Off");

/* One of the colours while the light goes around red, green and blue. */
uint8_t rainbow(uint32_t shift) {
    constexpr uint32_t speed = 4;
    constexpr uint32_t shades = 256;
    const uint32_t at = ((frameNumber() * speed) + (shift * shades)) % (3 * shades);
    if (at >= 2 * shades) {
        return 0;
    }
    return static_cast<uint8_t>(at < shades ? at : (2 * shades) - 1 - at);
}

Channels auraColor() {
    constexpr uint32_t blinkFrames = 12;
    if (aura == rainbowAura) {
        return {.red = rainbow(0), .green = rainbow(1), .blue = rainbow(2)};
    }
    if (aura == policeAura) {
        constexpr Channels red = {.red = 255, .green = 0, .blue = 0};
        constexpr Channels blue = {.red = 0, .green = 0, .blue = 255};
        return (frameNumber() / blinkFrames) % 2 == 0 ? red : blue;
    }
    if (aura == flickeringAura) {
        return auraColors[0];
    }
    if (aura == ownAura) {
        return channelsOf(ownAuraColor);
    }
    return auraColors[aura - 1];
}

/* Like a lamp with a bad contact: it stays on or off for a moment, never for the same time. */
bool isFlickeredOff() {
    constexpr uint32_t shortest = 6; /* frames */
    constexpr int32_t longer = 18;
    static bool isOff;
    static uint32_t changesAt;
    if (frameNumber() >= changesAt) {
        isOff = !isOff;
        changesAt = frameNumber() + shortest + static_cast<uint32_t>(randomBelow(longer));
    }
    return isOff;
}

void shine(const Player &player) {
    constexpr float strength = 4.0F;
    if (aura == flickeringAura && isFlickeredOff()) {
        return;
    }
    const Channels color = auraColor();
    menu::natives::light.call(player.position(), color.red, color.green, color.blue, static_cast<float>(auraRange),
                              strength);
}

/* --- The player ------------------------------------------------------------------------------ */

/* A frozen player can still walk, so this puts them back. */
void holdInPlace(const Player &player) {
    static Vec3 place;
    static Player held;
    if (!positionFrozen || !player || player.vehicle()) {
        held = {};
        return;
    }
    if (player != held) {
        held = player;
        place = player.position();
    }
    player.setPosition(place);
}

/* Keeps the player in the seat in a crash. */
void applySeatbelt(const Entity &player, bool on) {
    constexpr int32_t seatbeltFlag = 3;
    natives::pedKeepSeat.call(player, on);
    natives::pedSetFlag.call(player, seatbeltFlag, on);
}

EntitySwitch switches[] = {
    {positionFrozen, [](const Entity &player, bool on) { player.setFrozen(on); }},
    {seatbelt, applySeatbelt},
};

void swimFaster(const Player &player) {
    if (menu::natives::pedSwimming.call<bool>(player)) {
        player.moveBy(player.velocity() * (static_cast<float>(swimSpeed) * frameSeconds()));
    }
}

void frame() {
    const Player player = Player::current();
    holdInPlace(player);
    for (EntitySwitch &each : switches) {
        each.update(player);
    }
    if (!player) {
        return;
    }
    if (aura != 0) {
        shine(player);
    }
    if (swimSpeed != 0) {
        swimFaster(player);
    }
}

void fallOver() {
    constexpr Vec3 below = {.z = 0.5F};
    const Player player = Player::current();
    if (player.vehicle()) {
        showProblem("Get out of the vehicle first.");
    } else {
        knockOverAt(player.position() - below);
    }
}

void explode() {
    if (explosion != 0) {
        explodeAt(Player::current().position(), chosenExplosion(explosion), 1.0F);
    }
}

constexpr IntRange auraRanges = {.min = 1, .max = 30, .step = 1, .initial = 8};

constexpr Setting settings[] = {
    {"light_aura", aura, auraNames, 0},           {"light_aura_range", auraRange, auraRanges},
    {"light_aura_color", ownAuraColor, 0x00E5FF}, {"seatbelt", seatbelt, false},
    {"swim_speed", swimSpeed, swimNames, 0},
};

constexpr Item seatbeltItems[] = {
    Toggle("Seatbelt", seatbelt)
        .needs(needs<natives::pedKeepSeat, natives::pedSetFlag>)
        .about("You stay in your seat in a crash"),
};

constexpr Item swimFallItems[] = {
    Choice("Fast swim", swimSpeed, swimNames)
        .withoutPosition()
        .needs(needs<Entity::moveNeeds, menu::natives::pedSwimming>)
        .about("How much faster you swim"),
    Action("Fall over", fallOver)
        .foundBy("ragdoll")
        .needs(needs<natives::explosion>)
        .about("Your character goes limp for a moment; on foot only"),
    Toggle("Freeze position", positionFrozen)
        .needs(needs<natives::entityFreeze, natives::entityMove>)
        .about("You stay where you are and nothing moves you; not in a vehicle"),
};

constexpr Item flyItems[] = {
    Toggle("Superman", superman)
        .needs(needs<Entity::moveNeeds, natives::entityFreeze>)
        .about("Fly where you look: left stick, R1 up, L1 down, L3 fast; walls and the ground stop you"),
    Toggle("Jetpack", jetpack)
        .needs(needs<Entity::moveNeeds, natives::entityFreeze, natives::entityHeight, particleNeeds>)
        .about("Hold R1 to go up and L1 to go down; steer with the left stick, L3 is fast"),
};

constexpr Item powerItems[] = {
    Toggle("Hulk", hulk)
        .foundBy("god jump punch")
        .needs(needs<Entity::invincibleNeeds, Entity::moveNeeds, menu::natives::pedJumping,
                     menu::natives::pedMeleeTarget, natives::entityHeight>)
        .about("Nothing hurts you, you jump high and far, and your punches throw people and vehicles"),
    Toggle("Ghost rider", ghostRider)
        .needs(needs<particleNeeds>)
        .about("Flames on you and on your vehicle; they burn nothing"),
    Choice("Light aura", aura, auraNames).needs(needs<menu::natives::light>).about("A light that moves with you"),
    ColorPicker("Aura colour", ownAuraColor)
        .partOf([] { return aura == ownAura; })
        .needs(needs<menu::natives::light>)
        .about("The colour of that light"),
    Number("Aura range", auraRange, auraRanges, " m")
        .partOf([] { return aura != 0; })
        .needs(needs<menu::natives::light>)
        .about("How far the light reaches"),
};

constexpr Item explodeMyselfItems[] = {
    Choice("Explode myself", explosion, explosionNames)
        .onConfirm(explode)
        .needs(needs<natives::pedExplosion>)
        .about("Cross makes this explosion where you stand; most of them kill you"),
};

} // namespace

bool hulk;

const Feature abilitiesFeature = {.settings = settings, .frame = frame};

const Rows seatbeltRows = seatbeltItems;
const Rows swimFallRows = swimFallItems;
const Rows flyRows = flyItems;
const Rows powerRows = powerItems;
const Rows explodeMyselfRows = explodeMyselfItems;
