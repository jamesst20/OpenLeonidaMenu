#pragma once

#include "ol/explosion.hpp"
#include "ol/hash.hpp"
#include "ol/made.hpp"
#include "ol/motion.hpp"
#include "ol/native.hpp"
#include "ol/nearby.hpp"
#include "ol/person.hpp"
#include "ol/prop.hpp"
#include "ol/types.hpp"
#include "ol/vehicle.hpp"

/*
 * The world around the player. World itself has the time and the weather:
 *
 *     World::setTime({.hour = 21, .minute = 30});
 *     World::setWeather(Weather::Thunderstorm);
 *
 * What is in the world has functions of its own, and this header brings them along:
 *
 *     eachNear(EntityKind::Vehicle, 50.0F, visit);       what is around the player      nearby.hpp
 *     explodeAt(place, ExplosionKind::Rocket, 1.0F);     explosions                     explosion.hpp
 *     surfaceBelow(place, height);                       the ground and the water       motion.hpp
 *     requestVehicle(request, ready);                    new vehicles                   vehicle.hpp
 *     requestPerson(request, ready);                     new people and animals         person.hpp
 *     requestProp(request, ready);                       new objects                    prop.hpp
 *     madeEntities();                                    all that was made like this    made.hpp
 */

namespace ol {

struct TimeOfDay {
    int32_t hour = 0;   /* 0 to 23 */
    int32_t minute = 0; /* 0 to 59 */
};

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

class World {
  public:
    /* What the clock of the game says. */
    static TimeOfDay time();

    /* The game ignores a time that does not exist, such as 24:00. */
    static void setTime(const TimeOfDay &time);

    /* Less than 0 goes back. */
    static void addHours(int32_t hours);

    /* How many milliseconds a minute in the game takes. The game sets its own again now and then, so repeat this for as
     * long as it should last. */
    static constexpr int32_t normalMinute = 5000;
    static constexpr int32_t realMinute = 60000;
    static constexpr int32_t endlessMinute = INT32_MAX; /* the clock stands still */
    static void setMinuteLength(int32_t milliseconds);

    /* The sky changes slowly. `stays` keeps this weather until resetWeather(). Without it, the game
     * goes on to another one after a while. */
    static void setWeather(Weather weather, bool stays = true);

    /* Leaves the weather to the game again. */
    static void resetWeather();

    static constexpr auto timeNeeds = listOf<natives::timeSet, natives::timeAdd, addresses::clock>;
    static constexpr auto minuteNeeds = listOf<natives::timeSpeed>;
    static constexpr auto weatherNeeds = listOf<natives::weatherSet, natives::weatherClear>;
};

} // namespace ol
