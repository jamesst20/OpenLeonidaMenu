#include "vehicle/speedometer.hpp"

#include "vehicle/vehicle.hpp"

using namespace ol;

namespace speedometer {

namespace {

constexpr int32_t off = 0;
constexpr int32_t inMph = 2;
constexpr float mph = 2.237F;

constexpr TextBox boxes[] = {
    {.x = 2940.0F, .y = 1880.0F, .width = 760.0F, .height = 150.0F, .align = Align::Right},
    {.x = 1540.0F, .y = 1880.0F, .width = 760.0F, .height = 150.0F, .align = Align::Center},
    {.x = 2940.0F, .y = 1000.0F, .width = 760.0F, .height = 150.0F, .align = Align::Right},
    {.x = 2940.0F, .y = 120.0F, .width = 760.0F, .height = 150.0F, .align = Align::Right},
    {.x = 160.0F, .y = 1350.0F, .width = 760.0F, .height = 150.0F, .align = Align::Left},
};

} // namespace

int32_t unit;
const char *const unitNames[] = {"Off", "km/h", "mph", nullptr};

int32_t place;
const char *const placeNames[] = {
    "Bottom right", "Bottom centre", "Right, middle", "Top right", "Left, above the map", nullptr,
};
static_assert(count(placeNames) == count(boxes) + 1, "one name for each place");

int32_t height;

Speed inUnit(float metresPerSecond) {
    const bool isMph = unit == inMph;
    return {
        .number = static_cast<int32_t>(metresPerSecond * (isMph ? mph : kmh)),
        .unit = isMph ? " mph" : " km/h",
    };
}

void draw() {
    constexpr float step = 30.0F; /* how far one step of the height moves it */
    constexpr uint32_t white = 0xffffff;
    constexpr uint32_t grey = 0xd2d2d2;
    if (unit == off) {
        return;
    }
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        return;
    }
    char number[16];
    const Speed speed = inUnit(vehicle.speed());
    TextWriter(number).append(speed.number);
    TextBox box = boxes[place];
    box.y -= static_cast<float>(height) * step;
    const TextSpan spans[] = {
        {.text = number, .size = 110, .color = white},
        {.text = shownText(speed.unit), .size = 48, .color = grey},
    };
    showOverlayText(box, spans);
}

} // namespace speedometer
