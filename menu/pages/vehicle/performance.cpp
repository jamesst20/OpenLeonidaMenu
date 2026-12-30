#include "vehicle/performance.hpp"

#include "vehicle/handling_data.hpp"

using namespace ol;

namespace {

/* The game's own curve from the top speed in the handling to the one that the gears are made for. */
float gearedSpeed(float speed) {
    constexpr float mph = 0.44704F; /* metres per second */
    struct Point {
        float from;
        float to;
    };
    constexpr Point points[] = {
        {.from = 0.0F, .to = 0.0F},
        {.from = 200.0F * mph, .to = 180.0F * mph},
        {.from = 260.0F * mph, .to = 210.0F * mph},
        {.from = 300.0F * mph, .to = 300.0F * mph},
    };
    for (int32_t i = 1; i < count(points); i++) {
        const Point &start = points[i - 1];
        const Point &end = points[i];
        if (speed < end.from) {
            return start.to + ((end.to - start.to) * (speed - start.from) / (end.from - start.from));
        }
    }
    return speed;
}

/* The most power of an engine, in watts: it has a curve of how much of its torque there is at which speed. */
float powerOf(uintptr_t engine) {
    constexpr uintptr_t curvePlace = 0x10;
    constexpr uintptr_t torquePlace = 0x20;
    constexpr uintptr_t pointList = 0x20;
    constexpr uintptr_t pointCount = 0x28;
    constexpr int32_t mostPoints = 64;
    constexpr float radiansPerSecond = 2.0F * pi / 60.0F; /* one turn per minute */
    struct Point {
        float turns; /* per minute */
        float torque;
        uint32_t unknown[3];
    };
    static_assert(sizeof(Point) == 0x14, "engines must match the game");

    const uintptr_t curve = memory::readPointer(engine + curvePlace);
    const uintptr_t points = curve ? memory::readPointer(curve + pointList) : 0;
    const int32_t used = points ? memory::read<uint16_t>(curve + pointCount) : 0;
    float most = 0.0F;
    for (int32_t i = 0; i < used && i < mostPoints; i++) {
        const auto point = memory::read<Point>(points + (static_cast<uintptr_t>(i) * sizeof(Point)));
        const float power = point.torque * point.turns * radiansPerSecond;
        most = power > most ? power : most;
    }
    return most * memory::read<float>(engine + torquePlace);
}

/* Of the axle with the least. */
float gripOf(uintptr_t wheels) {
    constexpr uintptr_t gripPlace = 0x24;
    constexpr int32_t mostAxles = 8;
    const uintptr_t axles = memory::readPointer(wheels + HandlingAxles::list);
    const int32_t used = axles ? memory::read<uint16_t>(wheels + HandlingAxles::count) : 0;
    float least = 0.0F;
    for (int32_t i = 0; i < used && i < mostAxles; i++) {
        const auto grip = memory::read<float>(axles + (static_cast<uintptr_t>(i) * HandlingAxles::size) + gripPlace);
        least = i == 0 || grip < least ? grip : least;
    }
    return least;
}

/* Without the numbers there would be nothing but zeros. */
Performance performanceIn(const HandlingSections &handling) {
    constexpr uintptr_t massPlace = 0x8;
    constexpr uintptr_t topSpeedPlace = 0x9c;
    constexpr uintptr_t brakePlace = 0xb4;
    constexpr float bestPower = 324.0F; /* watts per kilogram */
    constexpr float bestBrakes = 0.7F;
    constexpr float worstGrip = 1.0F;
    constexpr float bestGrip = 2.67F;
    constexpr float light = 2000.0F; /* kilograms: up to here the mass does not count */

    const uintptr_t body = handling.find(menu::addresses::handlingBody);
    const uintptr_t engine = handling.find(menu::addresses::handlingEngine);
    const uintptr_t gears = handling.find(menu::addresses::handlingGears);
    const uintptr_t wheels = handling.find(menu::addresses::handlingWheels);
    const float mass = body ? memory::read<float>(body + massPlace) : 0.0F;
    if (!engine || !gears || !wheels || mass <= 0.0F) {
        return {};
    }
    const float grip = (gripOf(wheels) - worstGrip) / (bestGrip - worstGrip);
    const float agility = mass > light ? __builtin_sqrtf(__builtin_sqrtf(light / mass)) : 1.0F;
    return {
        .topSpeed = gearedSpeed(memory::read<float>(gears + topSpeedPlace)),
        .acceleration = clamp(__builtin_sqrtf(powerOf(engine) / mass / bestPower), 0.0F, 1.0F),
        .braking = clamp(memory::read<float>(wheels + brakePlace) / bestBrakes, 0.0F, 1.0F),
        .handling = clamp(grip * agility, 0.0F, 1.0F),
    };
}

} // namespace

Performance Performance::of(const Vehicle &vehicle) {
    return performanceIn(HandlingSections::of(vehicle.object()));
}

Performance Performance::of(VehicleModel model) {
    return performanceIn(HandlingSections::of(model));
}
