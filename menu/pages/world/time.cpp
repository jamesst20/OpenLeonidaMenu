#include "world/world.hpp"

using namespace ol;

namespace {

int32_t hour;
int32_t minute;
bool frozen;
int32_t speed;
int32_t slowMotion;
bool followRealTime;
int32_t timeZone; /* hours from UTC, as the game does not know the console's */

constexpr const char *speedNames[] = {"Game's own", "Real time", "x0.5", "x2", "x10", nullptr};
/* For World::setMinuteLength. */
constexpr int32_t minuteLengths[] = {World::normalMinute, World::realMinute, 10000, 2500, 500};
static_assert(count(speedNames) == count(minuteLengths) + 1, "one name for each speed");

constexpr const char *slowNames[] = {"Off", "x0.75", "x0.5", "x0.25", nullptr};
constexpr float slowScales[] = {1.0F, 0.75F, 0.5F, 0.25F};
static_assert(count(slowNames) == count(slowScales) + 1, "one name for each scale");

void readClock() {
    const TimeOfDay now = World::time();
    hour = now.hour;
    minute = now.minute;
}

void setClock() {
    World::setTime({.hour = hour, .minute = minute});
}

/* A time that the player picks would not last while the clock follows the real one. */
void pickTime() {
    followRealTime = false;
    setClock();
}

/* The clock then runs at the real speed, so it only has to be set when something else has changed it. */
void keepRealTime() {
    constexpr uint32_t checkFrames = 60;
    constexpr int32_t hourMinutes = 60;
    constexpr int32_t dayMinutes = 24 * hourMinutes;
    constexpr int32_t tolerance = 2;
    if (!followRealTime || frozen || frameNumber() % checkFrames != 0) {
        return;
    }
    int32_t now[6] = {}; // NOLINT(misc-const-correctness): the native writes year, month, day, hour, minute and second
    menu::natives::realTime.call(&now[0], &now[1], &now[2], &now[3], &now[4], &now[5]);
    if (now[0] == 0) {
        return;
    }
    const int32_t wanted = (((now[3] + timeZone) * hourMinutes) + now[4] + dayMinutes) % dayMinutes;
    readClock();
    const int32_t ahead = (((hour * hourMinutes) + minute) - wanted + dayMinutes) % dayMinutes;
    if (ahead > tolerance && ahead < dayMinutes - tolerance) {
        hour = wanted / hourMinutes;
        minute = wanted % hourMinutes;
        setClock();
    }
}

/* The game sets the normal speed again by itself. */
void keepSpeed() {
    constexpr uint32_t applyFrames = 30;
    static int32_t applied = World::normalMinute;
    const int32_t running = followRealTime ? World::realMinute : minuteLengths[speed];
    const int32_t wanted = frozen ? World::endlessMinute : running;
    const bool isTime = wanted != World::normalMinute && frameNumber() % applyFrames == 0;
    if (wanted != applied || isTime) {
        World::setMinuteLength(wanted);
        applied = wanted;
    }
}

constexpr IntRange zoneRange = {.min = -12, .max = 14, .step = 1, .initial = 0};

constexpr Setting settings[] = {
    {"freeze_time", frozen, false},
    {"clock_speed", speed, speedNames, 0},
    {"real_time", followRealTime, false},
    {"time_zone", timeZone, zoneRange},
};

template <int32_t hours> constexpr Item addHours(const char *label) {
    constexpr auto add = [] {
        followRealTime = false;
        World::addHours(hours);
        readClock();
    };
    return Action(label, add).needs(needs<World::timeNeeds>);
}

constexpr const OffsetId *setNeeds = needs<World::timeNeeds>;

template <int32_t presetHour> constexpr Item preset(const char *label) {
    constexpr auto set = [] {
        hour = presetHour;
        minute = 0;
        pickTime();
    };
    return Action(label, set).needs(setNeeds);
}

constexpr IntRange hourRange = {.min = 0, .max = 23, .step = 1, .initial = 0};
constexpr IntRange minuteRange = {.min = 0, .max = 59, .step = 1, .initial = 0};

constexpr const OffsetId *speedNeeds = needs<World::minuteNeeds>;

constexpr Item items[] = {
    Number("Hour", hour, hourRange).onChange(pickTime).needs(setNeeds).about("Sets the clock of the game"),
    Number("Minute", minute, minuteRange).onChange(pickTime).needs(setNeeds).about("Sets the clock of the game"),
    Toggle("Freeze time", frozen).needs(speedNeeds).about("The clock of the game stands still"),
    Choice("Clock speed", speed, speedNames)
        .withoutPosition()
        .needs(speedNeeds)
        .about("Real time: a minute in the game lasts as long as a real one"),
    Toggle("Follow the real time", followRealTime)
        .needs(needs<menu::natives::realTime, World::minuteNeeds, World::timeNeeds>)
        .about("The clock of the game shows the real time; set your time zone below"),
    Number("Hours from UTC", timeZone, zoneRange, " h")
        .partOf(followRealTime)
        .about("Your time zone, such as -5 for New York in winter"),
    addHours<1>("+1 hour"),
    addHours<-1>("-1 hour"),
    Choice("Slow motion", slowMotion, slowNames)
        .foundBy("slowmo bullet time")
        .needs(needs<World::slowMotionNeeds>)
        .about("Slows down the whole game"),
    Section("Presets"),
    preset<0>("Midnight 00:00"),
    preset<5>("Dawn 05:00"),
    preset<8>("Morning 08:00"),
    preset<12>("Noon 12:00"),
    preset<16>("Afternoon 16:00"),
    preset<19>("Sunset 19:00"),
    preset<22>("Night 22:00"),
};

} // namespace

const Feature timeFeature = {
    .settings = settings,
    .frame =
        [] {
            World::slowDown(slowScales[slowMotion]);
            keepSpeed();
            keepRealTime();
        },
};

const Page timePage = {
    .title = "Time & slow motion",
    .items = items,
    .opened = [](const Page & /*page*/) { readClock(); },
    .hasFixedRows = true,
};
