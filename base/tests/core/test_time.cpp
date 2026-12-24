#include "check.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

/* The clock and the weather of World. */

using namespace ol;

TEST(readsAndSetsTheClock) {
    using TimeSet = test::Recorded<natives::timeSet>;
    using TimeAdd = test::Recorded<natives::timeAdd>;
    using TimeSpeed = test::Recorded<natives::timeSpeed>;
    static constexpr int32_t clock[] = {14, 30, 12};
    test::start();
    CHECK_EQUAL(World::time().hour, 0); /* a version without a clock */
    TimeSet::use();
    TimeAdd::use();
    TimeSpeed::use();
    test::put(addresses::clock, clock);
    CHECK_EQUAL(World::time().hour, 14);
    CHECK_EQUAL(World::time().minute, 30);

    World::setTime({.hour = 21, .minute = 5});
    CHECK_EQUAL(TimeSet::args[0].i, 21);
    CHECK_EQUAL(TimeSet::args[1].i, 5);
    World::addHours(-2);
    CHECK_EQUAL(TimeAdd::args[0].i, -2);
    World::setMinuteLength(World::realMinute);
    CHECK_EQUAL(TimeSpeed::args[0].i, 60000);
}

TEST(changesTheWeather) {
    using WeatherSet = test::Recorded<natives::weatherSet>;
    using WeatherClear = test::Recorded<natives::weatherClear>;
    test::start();
    WeatherSet::use();
    WeatherClear::use();
    World::setWeather(Weather::Fog);
    CHECK_EQUAL(WeatherSet::args[0].u, textKeyOf("fog"));
    CHECK_EQUAL(WeatherSet::args[2].u, 1);
    World::setWeather(Weather::Rain, false);
    CHECK_EQUAL(WeatherSet::args[2].u, 0);
    CHECK_EQUAL(WeatherClear::count, 0);
    World::resetWeather();
    CHECK_EQUAL(WeatherClear::count, 1);
}
