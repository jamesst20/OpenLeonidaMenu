#include "common/picture_change.hpp"
#include "world/snow.hpp"
#include "world/weather_table.hpp"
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

constexpr const char *windNames[] = {"Natural", "Calm", "Breeze", "Windy", "Gale", "Storm", "Hurricane", nullptr};

struct Wind {
    float speed; /* meters per second; less than 0 for that of the weather */
    uint32_t name;
};

constexpr Wind winds[] = {
    {.speed = -1.0F, .name = 0},          {.speed = -1.0F, .name = 0xf6a16eb2}, {.speed = 6.0F, .name = 0x7aaf1f63},
    {.speed = 14.0F, .name = 0xe6909055}, {.speed = 24.0F, .name = 0x9555cc53}, {.speed = 40.0F, .name = 0x204210f2},
    {.speed = 60.0F, .name = 0x1f3a7411},
};
static_assert(count(windNames) == count(winds) + 1, "one name for each");

int32_t appliedWind;

/* The wind of the weather still counts when it is stronger. */
void keepWind() {
    constexpr uint32_t applyFrames = 60;
    const bool isTime = wind != 0 && frameNumber() % applyFrames == 0;
    if ((wind != appliedWind || isTime) && menu::natives::windSet.isKnown()) {
        menu::natives::windSet.call(winds[wind].speed);
        appliedWind = wind;
    }
}

/* --- Clouds ---------------------------------------------------------------------------------- */

int32_t clouds;

constexpr const char *cloudNames[] = {
    "Natural",   "None",  "Few",         "Scattered",      "Thin layer", "Thick layer",
    "Hurricane", "Mixed", "Heavy mixed", "Tropical storm", nullptr,
};
constexpr uint32_t cloudSets[] = {
    0, 0x5cef9fea, 0xa2db479f, 0x6c98f28e, 0x40ef5bd1, 0x147a144f, 0xbe0b318c, 0x591dc3da, 0xd1171f87, 0xfba80676,
};
static_assert(count(cloudNames) == count(cloudSets) + 1, "one name for each");

/* --- Fog and haze ---------------------------------------------------------------------------- */

int32_t fog;

constexpr const char *fogNames[] = {
    "Off", "Dense fog", "Sea fog", "Mist", "Haze", "Heavy haze", "Dust", "Smog", "Pitch black", nullptr,
};

ShownChange fogChanges[] = {
    ShownChange(0x97f0ee9f), ShownChange(0x4d71a6c0), ShownChange(0xddc4eb33), ShownChange(0x40e2b349),
    ShownChange(0x5593fa80), ShownChange(0xacf74fc1), ShownChange(0x21b4a78a), ShownChange(0xb0ff784c),
};
static_assert(count(fogNames) == count(fogChanges) + 2, "one name for each, and Off");

void keepFog() {
    if (!areKnown(needs<shownChangeNeeds>)) {
        return;
    }
    for (int32_t i = 0; i < count(fogChanges); i++) {
        fogChanges[i].update(fog == i + 1);
    }
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr Setting settings[] = {
    {"wet_ground", ground, groundNames, 0},
    {"wind", wind, windNames, 0},
    {"clouds", clouds, cloudNames, 0},
    {"fog", fog, fogNames, 0},
};

constexpr Item items[] = {
    Action("Natural weather", [] { menu::natives::weatherClear.call(); }).needs(needs<menu::natives::weatherClear>),
    Toggle("Hold the picked weather", hold),
    Choice("Ground", ground, groundNames).needs(groundNeeds),
    Toggle("Snow on the ground", snowyGround).needs(needs<snowyGroundNeeds>),
    Choice("Snowfall", snowfall, snowfallNames).needs(needs<snowfallNeeds>),
    Choice("Wind", wind, windNames).needs(needs<menu::natives::windSet>),
    Choice("Clouds", clouds, cloudNames).needs(needs<weatherTable::offsets>),
    Choice("Fog & haze", fog, fogNames).needs(needs<shownChangeNeeds>),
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
            weatherTable::reset();
            for (ShownChange &each : fogChanges) {
                each.reset();
            }
        },
    .frame =
        [] {
            keepGround();
            keepWind();
            keepFog();
            weatherTable::keep({.clouds = cloudSets[clouds], .wind = winds[wind].name});
        },
};

const Page weatherPage = {.title = "Weather Menu", .items = items};
