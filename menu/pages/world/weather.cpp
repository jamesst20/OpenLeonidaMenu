#include "common/picture_change.hpp"
#include "world/snow.hpp"
#include "world/weather_table.hpp"
#include "world/world.hpp"

using namespace ol;

namespace {

/* The game's names for them. */
enum class Weather : uint32_t {
    Sunny = textKeyOf("sunny"),
    Clear = textKeyOf("clear"),
    Clouds = textKeyOf("clouds"),
    Overcast = textKeyOf("overcast"),
    DarkOvercast = textKeyOf("overcastdark"),
    Misty = textKeyOf("misty"),
    Fog = textKeyOf("fog"),
    Drizzle = textKeyOf("drizzle"),
    Shower = textKeyOf("shower"),
    Rain = textKeyOf("rain"),
    Thunder = textKeyOf("thunder"),
    Thunderstorm = textKeyOf("thunderstorm"),
    Hurricane = textKeyOf("hurricane"),
    Sandstorm = textKeyOf("sandstorm"),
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
    {.speed = -1.0F, .name = 0},
    {.speed = -1.0F, .name = textKeyOf("w_mod_wind_verylight")},
    {.speed = 6.0F, .name = textKeyOf("w_mod_wind_light")},
    {.speed = 14.0F, .name = textKeyOf("w_mod_wind_mid")},
    {.speed = 24.0F, .name = textKeyOf("w_mod_wind_strong")},
    {.speed = 40.0F, .name = textKeyOf("w_mod_wind_storm")},
    {.speed = 60.0F, .name = textKeyOf("w_mod_wind_hurricane")},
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
    0,
    textKeyOf("cloudscape_cloudless"),
    textKeyOf("cloudscape_clear"),
    textKeyOf("cloudscape_scattered_clouds"),
    textKeyOf("cloudscape_thinlayer"),
    textKeyOf("cloudscape_thicklayer"),
    textKeyOf("cloudscape_hurricane"),
    textKeyOf("cloudscape_mixed"),
    textKeyOf("cloudscape_mixed_heavy"),
    textKeyOf("cloudscape_tropical_storm"),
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
