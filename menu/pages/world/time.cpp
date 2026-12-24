#include "world/world.hpp"

#include "common/slow_motion.hpp"

using namespace ol;

namespace {

int32_t hour;
int32_t minute;
bool frozen;
int32_t speed;
bool followRealTime;
int32_t timeZone; /* hours from UTC, as the game does not know the console's */

constexpr const char *speedNames[] = {"Game", "Real time", "x0.5", "x2", "x10", nullptr};
constexpr int32_t minuteLengths[] = {5000, 60000, 10000, 2500, 500}; /* of a minute in the game, in milliseconds */
static_assert(count(speedNames) == count(minuteLengths) + 1, "one name for each speed");

void readClock() {
    const uintptr_t clock = menu::addresses::clock.get();
    hour = memory::read<int32_t>(clock);
    minute = memory::read<int32_t>(clock + sizeof(int32_t));
}

void setClock() {
    menu::natives::timeSet.call(hour, minute, 0, 0);
}

/* A time that the player picks would not last while the clock follows the real one. */
void pickTime() {
    followRealTime = false;
    setClock();
}

constexpr int32_t realMinute = 60000;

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
    constexpr int32_t normal = minuteLengths[0];
    constexpr int32_t stopped = INT32_MAX;
    static int32_t applied = normal;
    const int32_t running = followRealTime ? realMinute : minuteLengths[speed];
    const int32_t wanted = frozen ? stopped : running;
    const bool isTime = wanted != normal && frameNumber() % applyFrames == 0;
    if (wanted != applied || isTime) {
        menu::natives::timeSpeed.call(wanted);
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
        menu::natives::timeAdd.call(hours, 0, 0, 0);
        readClock();
    };
    return Action(label, add).needs(needs<menu::natives::timeAdd>);
}

constexpr const OffsetId *setNeeds = needs<menu::natives::timeSet, menu::addresses::clock>;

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

constexpr const OffsetId *speedNeeds = needs<menu::natives::timeSpeed>;

constexpr Item items[] = {
    Number("Hour", hour, hourRange).onChange(pickTime).needs(setNeeds),
    Number("Minute", minute, minuteRange).onChange(pickTime).needs(setNeeds),
    Toggle("Freeze time", frozen).needs(speedNeeds),
    Choice("Clock speed", speed, speedNames).needs(speedNeeds),
    Toggle("Follow the real time", followRealTime)
        .needs(
            needs<menu::natives::realTime, menu::natives::timeSpeed, menu::natives::timeSet, menu::addresses::clock>),
    Number("Hours from UTC", timeZone, zoneRange),
    addHours<1>("+1 hour"),
    addHours<-1>("-1 hour"),
    slowMotion::item,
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
            slowMotion::update();
            keepSpeed();
            keepRealTime();
        },
};

const Page timePage = {.title = "Time Menu", .items = items, .opened = [](const Page & /*page*/) { readClock(); }};
