#include "ol/world.hpp"

#include "ol/memory.hpp"

namespace ol {

TimeOfDay World::time() {
    return memory::read<TimeOfDay>(addresses::clock.get());
}

void World::setTime(const TimeOfDay &time) {
    natives::timeSet.call(time.hour, time.minute, 0, 0);
}

void World::addHours(int32_t hours) {
    natives::timeAdd.call(hours, 0, 0, 0);
}

void World::setMinuteLength(int32_t milliseconds) {
    natives::timeSpeed.call(milliseconds);
}

void World::setWeather(Weather weather, bool stays) {
    natives::weatherSet.call(weather, true, stays, 0, 0, 0, true);
}

void World::resetWeather() {
    natives::weatherClear.call();
}

} // namespace ol
