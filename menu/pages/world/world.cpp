#include "world/world.hpp"

#include "world/density.hpp"

using namespace ol;

namespace {

bool ghostTown;
bool emp;

/* Traffic can drive on without an engine, so this also takes its speed away. */
void cutPower(const Entity &vehicle) {
    constexpr float speedLeft = 0.6F;
    cutEngine(vehicle);
    Vec3 velocity = vehicle.velocity();
    velocity.x *= speedLeft;
    velocity.y *= speedLeft;
    vehicle.setVelocity(velocity);
}

/* Each counts for one frame. */
void keepEmpty() {
    constexpr NativeId densities[] = {
        menu::natives::peopleDensity,
        menu::natives::streetPeopleDensity,
        menu::natives::scenarioDensity,
        menu::natives::trafficDensity,
    };
    for (const NativeId &density : densities) {
        density.call(0.0F);
    }
}

void frame() {
    constexpr uint32_t empFrames = 15;
    constexpr float empRadius = 100.0F; /* metres */
    static bool isEmpty;
    if (ghostTown) {
        keepEmpty();
        if (!isEmpty) {
            clearStreets();
        }
    }
    isEmpty = ghostTown;
    if (emp && frameNumber() % empFrames == 0) {
        eachNear(EntityKind::Vehicle, empRadius, cutPower);
    }
}

constexpr Item items[] = {
    Section("Environment"),
    Submenu("Weather Menu", weatherPage).icon(icons::umbrella),
    Submenu("Water Menu", waterPage),
    Submenu("Time Menu", timePage).icon(icons::clock),
    Submenu("Sky & Physics", skyPage),
    Section("People & traffic"),
    Submenu("Traffic", trafficPage).icon(icons::car),
    Number("People density (%)", peoplePercent, peopleRange).needs(needs<peopleDensityNeeds>),
    Toggle("Packed streets", packedStreets).needs(needs<trafficDensityNeeds, fillNeeds>),
    Submenu("Ped god mode", pedGodPage),
    Toggle("Ghost town", ghostTown)
        .needs(needs<menu::natives::peopleDensity, menu::natives::streetPeopleDensity, menu::natives::scenarioDensity,
                     menu::natives::trafficDensity>),
    Action("Fill the streets now", fillStreets).needs(needs<fillNeeds>),
    Toggle("EMP mode", emp).needs(needs<nearbyNeeds, natives::vehicleStartEngine, natives::entitySetVelocity>),
    Submenu("Clear area", clearPage),
    Submenu("Doors & safes", locksPage),
    Section("Special events"),
    Submenu("Chaos & Zombies", chaosPage),
};

} // namespace

void cutEngine(const Entity &vehicle) {
    natives::vehicleStartEngine.call(vehicle, false, true, false);
}

const Feature worldFeature = {.frame = frame};

const Page worldPage = {.title = "World Menu", .items = items};
