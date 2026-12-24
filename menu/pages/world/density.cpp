#include "world/density.hpp"

using namespace ol;

int32_t trafficPercent = normalPercent;
int32_t peoplePercent = normalPercent;
bool packedStreets;

namespace {

/*
 * The native for the traffic only makes it less, for one frame. For more, there is a number that the game multiplies
 * the wanted cars of each road by, which stays as it is. The game keeps to its limit for all of them by itself.
 */
void raiseTraffic(float factor) {
    const uintptr_t place = menu::addresses::trafficScale.get();
    if (memory::read<float>(place) != factor) {
        memory::write<float>(place, factor);
    }
}

void updateTraffic() {
    const int32_t percent = packedStreets ? trafficRange.max : trafficPercent;
    const float factor = static_cast<float>(percent) / 100.0F;
    if (factor < 1.0F) {
        menu::natives::trafficDensity.call(factor);
    }
    raiseTraffic(factor > 1.0F ? factor : 1.0F);
}

/* There is no more than normal: in busy streets the game is already at its limit for people. */
void updatePeople() {
    if (peoplePercent < normalPercent) {
        const float factor = static_cast<float>(peoplePercent) / 100.0F;
        menu::natives::peopleDensity.call(factor);
        menu::natives::streetPeopleDensity.call(factor);
        menu::natives::scenarioDensity.call(factor);
    }
}

void frame() {
    static bool wasPacked;
    updateTraffic();
    updatePeople();
    if (packedStreets && !wasPacked) {
        fillStreets();
    }
    wasPacked = packedStreets;
}

constexpr Setting settings[] = {
    {"traffic_density", trafficPercent, trafficRange},
    {"people_density", peoplePercent, peopleRange},
};

} // namespace

void fillStreets() {
    menu::natives::peopleFill.call();
    menu::natives::trafficFill.call();
}

const Feature densityFeature = {.settings = settings, .frame = frame};
