#include "world/snow.hpp"
#include "world/world.hpp"

using namespace ol;

namespace {

/* The game's names for them. */
enum class Weather : uint32_t {
    Sunny = 0x614a1f91,
    Clear = 0x36a83d84,
    Clouds = 0x30fdaf5c,
    Overcast = 0xbb898d2d,
    DarkOvercast = 0x19d4f1d9,
    Misty = 0x5974e8e5,
    Fog = 0xd61bde01,
    Drizzle = 0x995c7f44,
    Shower = 0xe72679d5,
    Rain = 0x54a69840,
    Thunder = 0xb677829f,
    Thunderstorm = 0x7c1c4a13,
    Hurricane = 0x320d0951,
    Sandstorm = 0xb17f6111,
};

bool hold = true;

constexpr int32_t unknown = -1; /* the menu may have been loaded before */

void setWeather(Weather weather) {
    menu::natives::weatherSet.call(weather, true, hold, 0, 0, 0, true);
    showHelp("The weather is changing. This takes a while.");
}

template <Weather weather> constexpr Item pick(const char *label) {
    return Action(label, [] { setWeather(weather); }).needs(needs<menu::natives::weatherSet>);
}

/* --- Wet ground ------------------------------------------------------------------------------ */

int32_t ground;

constexpr const char *groundNames[] = {"Natural", "Dry", "Damp", "Wet", "Soaked", nullptr};
constexpr float wetness[] = {0.0F, 0.0F, 0.3F, 0.65F, 1.0F}; /* the first is not used */
static_assert(count(groundNames) == count(wetness) + 1, "one name for each wetness");

int32_t appliedGround;

constexpr const OffsetId *groundNeeds =
    needs<menu::natives::wetnessSet, menu::natives::wetnessClear, menu::natives::puddlesSet,
          menu::natives::puddlesClear, menu::addresses::puddles, menu::addresses::puddlesWish,
          menu::addresses::shownWetness>;

/* What it was before, or less than 0 when that is not known. */
constexpr float unknownWetness = -1.0F;
float naturalWetness = unknownWetness;

/* The game stops working out how wet things look while the puddles are set, so that is up to us. */
void setGround(float wet) {
    if (memory::read<float>(menu::addresses::puddlesWish.get()) < 0.0F) {
        naturalWetness = memory::read<float>(menu::addresses::shownWetness.get());
    }
    menu::natives::wetnessSet.call(wet);
    menu::natives::puddlesSet.call(wet);
    memory::write<float>(menu::addresses::shownWetness.get(), wet);
}

/* It dries slowly by itself, so the old value goes back at once. */
void freeGround() {
    menu::natives::wetnessClear.call();
    menu::natives::puddlesClear.call();
    if (naturalWetness >= 0.0F) {
        memory::write<float>(menu::addresses::puddles.get(), naturalWetness);
        memory::write<float>(menu::addresses::shownWetness.get(), naturalWetness);
        naturalWetness = unknownWetness;
    }
}

/* The game leaves it alone once it is set, but a mission may change it. */
void keepGround() {
    constexpr uint32_t applyFrames = 60;
    const bool isTime = ground != 0 && frameNumber() % applyFrames == 0;
    if ((ground == appliedGround && !isTime) || !areKnown(groundNeeds)) {
        return;
    }
    if (ground == 0) {
        freeGround();
    } else {
        setGround(wetness[ground]);
    }
    appliedGround = ground;
}

/* --- Wind ------------------------------------------------------------------------------------ */

int32_t wind;

constexpr const char *windNames[] = {"Natural", "Breeze", "Windy", "Gale", "Storm", "Hurricane", nullptr};
constexpr float windSpeeds[] = {-1.0F, 6.0F, 14.0F, 24.0F, 40.0F, 60.0F}; /* meters per second */
static_assert(count(windNames) == count(windSpeeds) + 1, "one name for each speed");

int32_t appliedWind;

/* The wind of the weather still counts when it is stronger. */
void keepWind() {
    constexpr uint32_t applyFrames = 60;
    const bool isTime = wind != 0 && frameNumber() % applyFrames == 0;
    if ((wind != appliedWind || isTime) && menu::natives::windSet.isKnown()) {
        menu::natives::windSet.call(windSpeeds[wind]);
        appliedWind = wind;
    }
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr Setting settings[] = {
    {"wet_ground", ground, groundNames, 0},
    {"wind", wind, windNames, 0},
};

constexpr Item items[] = {
    Action("Natural weather", [] { menu::natives::weatherClear.call(); }).needs(needs<menu::natives::weatherClear>),
    Toggle("Hold the picked weather", hold),
    Choice("Ground", ground, groundNames).needs(groundNeeds),
    Toggle("Snow on the ground", snowyGround).needs(needs<snowyGroundNeeds>),
    Choice("Snowfall", snowfall, snowfallNames).needs(needs<snowfallNeeds>),
    Choice("Wind", wind, windNames).needs(needs<menu::natives::windSet>),
    Section("Weather"),
    pick<Weather::Sunny>("Sunny"),
    pick<Weather::Clear>("Clear"),
    pick<Weather::Clouds>("Clouds"),
    pick<Weather::Overcast>("Overcast"),
    pick<Weather::DarkOvercast>("Dark overcast"),
    pick<Weather::Misty>("Misty"),
    pick<Weather::Fog>("Fog"),
    pick<Weather::Drizzle>("Drizzle"),
    pick<Weather::Shower>("Shower"),
    pick<Weather::Rain>("Rain"),
    pick<Weather::Thunder>("Thunder"),
    pick<Weather::Thunderstorm>("Thunderstorm"),
    pick<Weather::Hurricane>("Hurricane"),
    pick<Weather::Sandstorm>("Sandstorm"),
};

} // namespace

const Feature weatherFeature = {
    .settings = settings,
    .init =
        [] {
            appliedGround = appliedWind = unknown;
            naturalWetness = unknownWetness;
        },
    .frame =
        [] {
            keepGround();
            keepWind();
        },
};

const Page weatherPage = {.title = "Weather Menu", .items = items};
