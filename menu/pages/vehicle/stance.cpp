#include "vehicle/stance.hpp"

using namespace ol;

namespace {

/* --- The parts ------------------------------------------------------------------------------- */

enum class Axle : uint8_t { Both, Front, Rear };
constexpr int32_t axles = static_cast<int32_t>(Axle::Rear) + 1;
constexpr const char *axleNames[] = {"All", "Front", "Rear", nullptr};
static_assert(count(axleNames) == axles + 1, "one name for each");

/* The game has a part for each step of these, for all wheels and for each axle. */
struct Measure {
    const char *key; /* in the names of the parts */
    const char *less;
    const char *more;
    PartSlot slots[axles];
};

constexpr PartSlot slotOf(const char *name) {
    return PartSlot{textKeyOf(name)};
}

constexpr Measure measures[] = {
    {
        .key = "suspension",
        .less = "lower",
        .more = "raise",
        .slots =
            {
                PartSlot::Suspension,
                PartSlot::FrontSuspension,
                PartSlot::RearSuspension,
            },
    },
    {
        .key = "wheel_camber",
        .less = "decrease",
        .more = "increase",
        .slots =
            {
                slotOf("wheel_camber"),
                slotOf("wheel_camber_front"),
                slotOf("wheel_camber_rear"),
            },
    },
    {
        .key = "wheel_spacing",
        .less = "decrease",
        .more = "increase",
        .slots =
            {
                slotOf("wheel_spacing"),
                slotOf("wheel_spacing_front"),
                slotOf("wheel_spacing_rear"),
            },
    },
    {
        .key = "rim_size",
        .less = "decrease",
        .more = "increase",
        .slots =
            {
                PartSlot::RimSize,
                slotOf("wheel_rim_size_front"),
                slotOf("wheel_rim_size_rear"),
            },
    },
    {
        .key = "wheel_size",
        .less = "decrease",
        .more = "increase",
        .slots =
            {
                slotOf("wheel_size"),
                slotOf("wheel_size_front"),
                slotOf("wheel_size_rear"),
            },
    },
    {
        .key = "wheel_width",
        .less = "decrease",
        .more = "increase",
        .slots =
            {
                slotOf("wheel_width"),
                slotOf("wheel_width_front"),
                slotOf("wheel_width_rear"),
            },
    },
};
constexpr int32_t measureCount = count(measures);

constexpr IntRange ranges[measureCount] = {
    {.min = -30, .max = 30, .step = 1, .initial = 0}, {.min = -10, .max = 10, .step = 1, .initial = 0},
    {.min = -8, .max = 30, .step = 1, .initial = 0},  {.min = -15, .max = 20, .step = 1, .initial = 0},
    {.min = -8, .max = 15, .step = 1, .initial = 0},  {.min = -6, .max = 10, .step = 1, .initial = 0},
};
constexpr int32_t widthMeasure = 5;

/* The part for a step other than 0, such as cmn_statmod_wheel_size_front_increase_04. */
uint32_t partFor(int32_t measure, Axle axle, int32_t step) {
    constexpr const char *sides[axles] = {"_", "_front_", "_rear_"};
    const Measure &kind = measures[measure];
    const int32_t size = step < 0 ? -step : step;
    /* The game spells these few in another way. */
    const bool isOdd = measure == widthMeasure && axle != Axle::Both && step >= 4;
    char name[64];
    TextWriter(name).append("cmn_statmod_", kind.key, sides[static_cast<int32_t>(axle)],
                            step < 0 ? kind.less : kind.more, isOdd ? "" : "_", size < 10 ? "0" : "", size);
    return textKeyOf(name);
}

/* The step that a part is for. 0 for none, and for a part that is not one of these. */
int32_t stepOf(int32_t measure, Axle axle, uint32_t part) {
    const IntRange &range = ranges[measure];
    for (int32_t step = range.min; part != 0 && step <= range.max; step++) {
        if (step != 0 && partFor(measure, axle, step) == part) {
            return step;
        }
    }
    return 0;
}

constexpr auto tyreColourSlot = PartSlot{0xf3bd038d};

constexpr const char *tyreColourNames[] = {
    "Its own", "Grey",   "White",    "Red",          "Orange",       "Yellow",       "Lime",  "Dark green",
    "Blue",    "Purple", "Hot pink", "Like paint 1", "Like paint 2", "Like paint 3", nullptr,
};
constexpr uint32_t tyreColours[] = {
    0,          0x0f52db0c, 0xfdd197a6, 0xfd9abd13, 0x42371e24, 0xc36f122a, 0x3da81f6b,
    0xe37a4838, 0x7f900a41, 0x0053b6ba, 0xf4998f13, 0xa939b2b8, 0x767b4d3c, 0x84b5e9b1,
};
static_assert(count(tyreColourNames) == count(tyreColours) + 1, "one name for each colour");

/* --- What the vehicles had ------------------------------------------------------------------- */

constexpr int32_t slotCount = (measureCount * axles) + 1;

constexpr int32_t placeOf(int32_t measure, Axle axle) {
    return (measure * axles) + static_cast<int32_t>(axle);
}

constexpr int32_t tyreColourPlace = slotCount - 1;

PartSlot slotAt(int32_t place) {
    return place == tyreColourPlace ? tyreColourSlot : measures[place / axles].slots[place % axles];
}

void setPart(const Vehicle &vehicle, PartSlot slot, uint32_t part) {
    if (part != 0) {
        vehicle.fit({.id = part, .slot = slot});
    } else {
        vehicle.takeOff(slot);
    }
}

/* The parts of a vehicle in all slots of this page. */
struct Stance {
    Vehicle vehicle;
    uint32_t parts[slotCount] = {};
};

Stance stanceOf(const Vehicle &vehicle) {
    Stance stance = {.vehicle = vehicle};
    for (int32_t i = 0; i < slotCount; i++) {
        stance.parts[i] = vehicle.partIn(slotAt(i)).id;
    }
    return stance;
}

/* The last few vehicles that were changed, as they were before that. */
Stance stock[8];

const Stance *stockOf(const Vehicle &vehicle) {
    for (const Stance &each : stock) {
        if (each.vehicle == vehicle) {
            return &each;
        }
    }
    return nullptr;
}

const Stance &rememberStock(const Vehicle &vehicle) {
    static int32_t next;
    if (const Stance *known = stockOf(vehicle)) {
        return *known;
    }
    Stance &place = stock[next];
    next = (next + 1) % count(stock);
    place = stanceOf(vehicle);
    return place;
}

/* --- The page -------------------------------------------------------------------------------- */

Vehicle shown; /* the one whose values are on the page */
int32_t axle;  /* an Axle */
int32_t steps[measureCount];
int32_t tyreColour;
uint32_t changedAt;
bool isSettling;

void showValuesOf(const Stance &stance) {
    for (int32_t i = 0; i < measureCount; i++) {
        const auto side = static_cast<Axle>(axle);
        steps[i] = stepOf(i, side, stance.parts[placeOf(i, side)]);
    }
    const uint32_t colour = stance.parts[tyreColourPlace];
    tyreColour = 0;
    for (int32_t i = 1; i < count(tyreColours); i++) {
        if (tyreColours[i] == colour) {
            tyreColour = i;
        }
    }
}

void showValues() {
    showValuesOf(stanceOf(shown));
}

void open(const Page & /*page*/) {
    shown = Player::current().lastVehicle();
    showValues();
}

/* The vehicle to change, or an empty one. */
Vehicle vehicleToChange() {
    if (!shown) {
        showProblem("Get in a vehicle first.");
    }
    return shown;
}

/* A vehicle that stands still does not move to its new height until something wakes it. */
void settle() {
    changedAt = frameNumber();
    isSettling = true;
}

void changeMeasure(const Item &item) {
    const auto measure = static_cast<int32_t>(&item.context<int32_t>() - steps);
    const Vehicle vehicle = vehicleToChange();
    if (!vehicle) {
        steps[measure] = 0;
        return;
    }
    const auto side = static_cast<Axle>(axle);
    const uint32_t stockPart = rememberStock(vehicle).parts[placeOf(measure, side)];
    uint32_t part = 0;
    if (steps[measure] != 0) {
        part = partFor(measure, side, steps[measure]);
    } else if (stepOf(measure, side, stockPart) == 0) {
        part = stockPart; /* one that this page has no number for */
    }
    setPart(vehicle, measures[measure].slots[axle], part);
    settle();
}

void changeTyreColour() {
    const Vehicle vehicle = vehicleToChange();
    if (!vehicle) {
        tyreColour = 0;
        return;
    }
    const uint32_t stockPart = rememberStock(vehicle).parts[tyreColourPlace];
    setPart(vehicle, tyreColourSlot, tyreColour != 0 ? tyreColours[tyreColour] : stockPart);
}

void reset() {
    const Vehicle vehicle = vehicleToChange();
    const Stance *const before = vehicle ? stockOf(vehicle) : nullptr;
    if (!before) {
        return;
    }
    for (int32_t i = 0; i < slotCount; i++) {
        setPart(vehicle, slotAt(i), before->parts[i]);
    }
    showValuesOf(*before); /* the game needs a moment to change the parts */
    settle();
}

void frame() {
    constexpr uint32_t settleFrames = 60;
    constexpr uint32_t framesBetween = 10;
    if (frameNumber() % framesBetween != 0) {
        return;
    }
    if (isSettling) {
        menu::natives::entityWake.call(shown);
        isSettling = frameNumber() - changedAt < settleFrames;
    }
    if (isMenuOpen() && Player::current().lastVehicle() != shown) {
        shown = Player::current().lastVehicle();
        isSettling = false;
        showValues();
    }
}

constexpr const OffsetId *partNeeds = needs<Vehicle::partNeeds, menu::natives::entityWake>;

constexpr Item measureItem(const char *label, int32_t measure) {
    return Number(label, steps[measure], ranges[measure])
        .onChange(changeMeasure)
        .with(&steps[measure])
        .needs(partNeeds);
}

constexpr Item items[] = {
    Choice("Wheels", axle, axleNames)
        .onChange(showValues)
        .needs(partNeeds)
        .about("The wheels that the rows below change"),
    measureItem("Ride height", 0).about("How high your vehicle stands above the road"),
    measureItem("Camber", 1).about("How far the wheels lean in or out"),
    measureItem("Track width", 2).about("How far apart the left and right wheels are"),
    measureItem("Rim size", 3).about("The metal part of the wheel, without the tyre"),
    measureItem("Wheel size", 4).about("The whole wheel, with the tyre"),
    measureItem("Wheel width", widthMeasure).about("How wide each wheel is"),
    Section("Tyres"),
    Choice("Tyre colour", tyreColour, tyreColourNames)
        .onChange(changeTyreColour)
        .needs(needs<Vehicle::partNeeds>)
        .about("Like paint takes a colour of your vehicle"),
    Section("Back to normal"),
    Action("Reset stance & tyres", reset).needs(partNeeds).about("As your vehicle was before you changed it here"),
};

} // namespace

const Feature stanceFeature = {.frame = frame};

const Page stancePage = {.title = "Stance & wheels", .items = items, .opened = open, .hasFixedRows = true};
