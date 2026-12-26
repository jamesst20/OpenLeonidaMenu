#include "world/world.hpp"

#include "common/common.hpp"
#include "world/snow.hpp"

using namespace ol;

namespace {

int32_t weather;
bool keepsWeather;
bool clockStands;
bool clockRaces;

constexpr const char *weatherNames[] = {"Sunny", "Clear",   "Clouds",       "Overcast",  "Dark clouds", "Misty",
                                        "Fog",   "Drizzle", "Shower",       "Rain",      "Thunder",     "Thunderstorm",
                                        "Hurricane", "Sandstorm", nullptr};
constexpr Weather weathers[] = {Weather::Sunny,     Weather::Clear,        Weather::Clouds,    Weather::Overcast,
                                Weather::DarkOvercast, Weather::Misty,     Weather::Fog,       Weather::Drizzle,
                                Weather::Shower,    Weather::Rain,         Weather::Thunder,   Weather::Thunderstorm,
                                Weather::Hurricane, Weather::Sandstorm};
static_assert(count(weathers) == count(weatherNames) - 1);

struct Preset {
    const char *name;
    TimeOfDay time;
};

constexpr Preset presets[] = {
    {.name = "Dawn, 05:30", .time = {.hour = 5, .minute = 30}},   {.name = "Morning, 08:00", .time = {.hour = 8}},
    {.name = "Noon, 12:00", .time = {.hour = 12}},                {.name = "Sunset, 19:00", .time = {.hour = 19}},
    {.name = "Night, 22:00", .time = {.hour = 22}},               {.name = "Midnight, 00:00", .time = {}},
};

void usePreset(const Item &item) {
    World::setTime(item.context<Preset>().time);
}

void writeTime(TextWriter &out) {
    const TimeOfDay now = World::time();
    out.append(now.hour, now.minute < 10 ? ":0" : ":", now.minute);
}

/* The game sets its own speed again now and then. */
void frame() {
    static bool wasChanged;
    const bool isChanged = clockStands || clockRaces;
    if (isChanged && isEvery(30)) {
        constexpr int32_t fastMinute = 40;
        World::setMinuteLength(clockStands ? World::endlessMinute : fastMinute);
    } else if (!isChanged && wasChanged) {
        World::setMinuteLength(World::normalMinute);
    }
    wasChanged = isChanged;
}

void useWeather() {
    World::setWeather(weathers[weather], keepsWeather);
}

constexpr Setting settings[] = {
    {"world_weather", weather, weatherNames, 0},
    {"world_keep_weather", keepsWeather, true},
    {"world_clock_stands", clockStands, false},
    {"world_clock_races", clockRaces, false},
};

constexpr auto timeOf = [](const Preset &preset) {
    return Action(preset.name, usePreset).with(&preset).needs(needs<World::timeNeeds>);
};

constexpr Item items[] = {
    Section("Weather"),
    Choice("Weather", weather, weatherNames)
        .icon(icons::umbrella)
        .about("Press Cross to use it. The sky changes slowly.")
        .onConfirm(useWeather)
        .needs(needs<World::weatherNeeds>),
    Toggle("Keep this weather", keepsWeather),
    Action("Natural weather", World::resetWeather).needs(needs<World::weatherNeeds>),
    Section("Snow"),
    Choice("Snowfall", snowfall, snowfallNames).needs(needs<snowfallNeeds>).about("In any weather and any season."),
    Toggle("Snow on the ground", snowyGround).needs(needs<snowyGroundNeeds>).about("Covers the ground around you."),
    Section("Time"),
    Info("Now", writeTime).icon(icons::clock).needs(needs<World::timeNeeds>),
    Action("One hour later", [] { World::addHours(1); }).needs(needs<World::timeNeeds>),
    Action("One hour earlier", [] { World::addHours(-1); }).needs(needs<World::timeNeeds>),
    Toggle("Stop the clock", clockStands).onChange([] { clockRaces = false; }).needs(needs<World::minuteNeeds>),
    Toggle("Fast clock", clockRaces)
        .about("The sky races by, a day in about a minute.")
        .onChange([] { clockStands = false; })
        .needs(needs<World::minuteNeeds>),
    timeOf(presets[0]),
    timeOf(presets[1]),
    timeOf(presets[2]),
    timeOf(presets[3]),
    timeOf(presets[4]),
    timeOf(presets[5]),
};

} // namespace

const Feature worldFeature = {.settings = settings, .frame = frame};

const Page worldPage = {.title = "World", .items = items};
