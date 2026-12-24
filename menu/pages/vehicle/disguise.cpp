#include "vehicle/disguise.hpp"

#include "vehicle/ufo.hpp"

using namespace ol;

namespace disguise {

int32_t choice;
const char *const names[] = {
    "Off",          "Sofa",         "Bed",      "Pool table",          "Table tennis table",
    "Picnic table", "Food cart",    "Dumpster", "Portable toilet",     "Phone booth",
    "Bus stop",     "Tent",         "Hay bale", "Shipping container",  "Rowboat",
    "Horse statue", "Hospital bed", "Coffin",   "Inflatable flamingo", "Piano",
    "Giant skull",  nullptr,
};

int32_t height;

} // namespace disguise

namespace {

enum class Turn : uint8_t { None, Back, Over };

struct Model {
    uint64_t id = 0;
    Turn turn = Turn::None; /* for one that would face backwards, or lie upside down */
    float ahead = 0.0F;     /* metres, to bring its seat under the driver */
};

// NOLINTBEGIN(modernize-use-designated-initializers): a table in the order of Model
constexpr Model models[] = {
    {0},
    {0x2c89e0d0dc2be180, Turn::Back, -0.5F},
    {0xfa542a80ac73d13e},
    {0x85d0327384c390fc},
    {0x3770ecbb610e6414},
    {0xc9a080563ffe1102},
    {0x3b0d9191351a608f},
    {0x562d22a2b2a59d6a},
    {0x356ecf3f4d9c0b81},
    {0xc1664349dda6d6f7},
    {0x431a581300203211, Turn::Back, 0.6F},
    {0xa81ad15e2c3228fb},
    {0x55bc8c6f52ed91cc},
    {0x132e2bf3c9dd250d},
    {0x754cc4c8cb125cb1, Turn::Over},
    {0xdd53a29135fe34ba, Turn::Back},
    {0x69a90ee1885248a2},
    {0xbfbe1f3f93a833ce},
    {0xcdab24e13c8e6672, Turn::Back, -0.5F},
    {0xe59f5e488a5ed79f},
    {0xced5a017fa6a2c9f, Turn::Back},
};
// NOLINTEND(modernize-use-designated-initializers)
static_assert(count(disguise::names) == count(models) + 1, "a model for each name");

Shell shell;
int32_t worn;       /* the choice that is on the vehicle, or on its way */
int32_t wornHeight; /* centimetres */
bool isLoading;

/* The vehicle to disguise. The one with the UFO around it has a shell already. */
Vehicle wanted() {
    return disguise::choice != 0 && !ufoOn ? Player::current().vehicle() : Vehicle();
}

Vec3 degreesOf(Turn turn) {
    constexpr float half = 180.0F;
    return {.y = turn == Turn::Over ? half : 0.0F, .z = turn == Turn::Back ? half : 0.0F};
}

/* Of the object after it was turned. */
Bounds turnedBounds(const Entity &object, Turn turn) {
    const Bounds bounds = propBounds(object);
    if (turn == Turn::Back) {
        return {
            .min = {.x = -bounds.max.x, .y = -bounds.max.y, .z = bounds.min.z},
            .max = {.x = -bounds.min.x, .y = -bounds.min.y, .z = bounds.max.z},
        };
    }
    if (turn == Turn::Over) {
        return {
            .min = {.x = -bounds.max.x, .y = bounds.min.y, .z = -bounds.max.z},
            .max = {.x = -bounds.min.x, .y = bounds.max.y, .z = -bounds.min.z},
        };
    }
    return bounds;
}

/* Around the driver, and as low as the wheels of the vehicle. */
Shell::Place placeOf(const Entity &object, const Vehicle &vehicle) {
    constexpr float centimetre = 0.01F;
    const Model &model = models[worn];
    const Bounds bounds = turnedBounds(object, model.turn);
    const Vec3 driver = Player::current().position() - vehicle.position();
    const Vec3 middle = (bounds.min + bounds.max) * 0.5F;
    return {
        .offset =
            {
                .x = driver.dot(vehicle.right()) - middle.x,
                .y = driver.dot(vehicle.forward()) - middle.y + model.ahead,
                .z = propBounds(vehicle).min.z - bounds.min.z + (static_cast<float>(wornHeight) * centimetre),
            },
        .turn = degreesOf(model.turn),
    };
}

void objectCame(const Entity &object) {
    isLoading = false;
    const Vehicle vehicle = wanted();
    if (!object) {
        showHelp("The disguise did not load. Try again.");
        disguise::choice = 0;
    } else if (!vehicle || worn != disguise::choice) {
        object.remove();
    } else {
        wornHeight = disguise::height;
        shell.put(object, vehicle, placeOf(object, vehicle));
    }
}

/* It comes above the vehicle, where it touches nothing. */
void askFor(int32_t choice, const Vehicle &vehicle) {
    constexpr Vec3 above = {.z = 30.0F}; /* metres */
    const PropRequest request = {
        .model = models[choice].id,
        .position = vehicle.position() + above,
        .forward = vehicle.forward(),
    };
    if (requestProp(request, objectCame)) {
        worn = choice;
        isLoading = true;
    }
}

/* Whoever gets out finds the vehicle as it was, and the next one that they drive gets the disguise. */
void frame() {
    const Vehicle vehicle = wanted();
    if (shell.isOn() && (worn != disguise::choice || shell.vehicle() != vehicle || !vehicle || !shell.object())) {
        shell.takeOff();
    }
    if (!shell.isOn()) {
        if (vehicle && !isLoading) {
            askFor(disguise::choice, vehicle);
        }
    } else if (wornHeight != disguise::height) {
        wornHeight = disguise::height;
        shell.move(placeOf(shell.object(), vehicle));
    }
}

void reset() {
    shell.forget();
    isLoading = false;
}

} // namespace

const Feature disguiseFeature = {.init = reset, .frame = frame};
