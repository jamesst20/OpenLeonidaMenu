#include "vehicle/tuning.hpp"

#include "vehicle/customize.hpp"
#include "vehicle/paints.hpp"
#include "vehicle/part_room.hpp"

using namespace ol;

namespace {

constexpr PartSlot performanceSlots[] = {
    PartSlot::Brakes,
    PartSlot::Induction,
    PartSlot::Transmission,
    PartSlot::Boost,
};
constexpr uint32_t bestParts[] = {0xe9c70ed1, 0x03b0dbd7, 0x20d4dd0a, 0x587b20f4};
constexpr int32_t performanceParts = count(performanceSlots);

bool rainbow;
int32_t rainbowSpeed;

/* Puts a part in a slot, or only takes out what is there when it is 0. */
void fit(const Vehicle &vehicle, PartSlot slot, uint32_t part) {
    if (part != 0) {
        vehicle.fit({.id = part, .slot = slot});
    } else {
        vehicle.takeOff(slot);
    }
}

template <int32_t size>
void fitAll(const Vehicle &vehicle, const PartSlot (&slots)[size], const uint32_t (&parts)[size]) {
    for (int32_t i = 0; i < size; i++) {
        fit(vehicle, slots[i], parts[i]);
    }
}

/* What a customised car gets another one of, when its model has a choice. */
constexpr PartSlot styleSlots[] = {
    PartSlot::BodyKit, PartSlot::FrontBumper, PartSlot::RearBumper, PartSlot::Splitter, PartSlot::Skirts,
    PartSlot::Bonnet,  PartSlot::Grill,       PartSlot::Spoiler,    PartSlot::Diffuser, PartSlot::Exhaust,
    PartSlot::Rims,    PartSlot::Roof,        PartSlot::Mirrors,
};

/* One of the parts for a slot, or an empty part when there is none. */
VehiclePart randomPart(List<const VehiclePart> parts, PartSlot slot) {
    VehiclePart chosen;
    int32_t found = 0;
    for (const VehiclePart &part : parts) {
        if (part.slot == slot && randomBelow(++found) == 0) {
            chosen = part;
        }
    }
    return chosen;
}

/* A vehicle gets its own parts back when the player leaves it for another one. */
class PerformanceKit {
  public:
    void update(const Vehicle &vehicle) {
        const bool isOther = vehicle && vehicle != tuned_;
        if (tuned_.handle() && (!maxPerformance || isOther)) {
            fitAll(tuned_, performanceSlots, normal_);
            tuned_ = {};
        }
        if (maxPerformance && vehicle && !tuned_.handle()) {
            for (int32_t i = 0; i < performanceParts; i++) {
                normal_[i] = vehicle.partIn(performanceSlots[i]).id;
            }
            fitAll(vehicle, performanceSlots, bestParts);
            tuned_ = vehicle;
        }
    }

  private:
    Vehicle tuned_;
    uint32_t normal_[performanceParts] = {};
};

void showRainbow(const Vehicle &vehicle) {
    constexpr int32_t framesForOne = 60; /* at the lowest speed */
    static uint32_t step;
    if (vehicle && frameNumber() % static_cast<uint32_t>(framesForOne / rainbowSpeed) == 0) {
        paintRainbow(vehicle, step++);
    }
}

void frame() {
    constexpr uint32_t kitFrames = 30;
    static PerformanceKit kit;
    const Vehicle vehicle = Player::current().vehicle();
    if (frameNumber() % kitFrames == 0) {
        kit.update(vehicle);
    }
    if (rainbow) {
        showRainbow(vehicle);
    }
}

constexpr IntRange speedRange = {.min = 1, .max = 10, .step = 1, .initial = 3};

const Setting settings[] = {
    {"max_performance", maxPerformance, false},
    {"rainbow_paint", rainbow, false},
    {"rainbow_speed", rainbowSpeed, speedRange},
};

/* --- The pages ------------------------------------------------------------------------------- */

template <int32_t size> void paint(const PartSlot (&layers)[size], const uint32_t (&parts)[size]) {
    if (const Vehicle vehicle = Player::current().lastVehicle()) {
        fitAll(vehicle, layers, parts);
    } else {
        showProblem("Get in a vehicle first.");
    }
}

constexpr int32_t mostPaints = 64;
Item colourItems[mostPaints];
Item finishItems[mostPaints];
Page colourPage;
Page finishPage;

void openPages(const Page & /*page*/) {
    int32_t used = 0;
    for (const PaintColour &colour : paintColours) {
        colourItems[used++] =
            Action(colour.name, [](const Item &item) { paint(paintLayers, item.context<PaintColour>().parts); })
                .with(&colour)
                .color(colour.color)
                .needs(needs<Vehicle::partNeeds>);
    }
    colourPage = {.title = "Colour", .items = {colourItems, used}};
    used = 0;
    for (const PaintFinish &finish : paintFinishes) {
        finishItems[used++] =
            Action(finish.name, [](const Item &item) { paint(finishLayers, item.context<PaintFinish>().parts); })
                .with(&finish)
                .needs(needs<Vehicle::partNeeds>);
    }
    finishPage = {.title = "Finish", .items = {finishItems, used}};
}

constexpr Item items[] = {
    Section("Colour"),
    Submenu("Colour", colourPage),
    Submenu("Finish", finishPage),
    Submenu("Garage paints", garagePaintPage).about("The paints that the garages of the game offer for your vehicle"),
    Section("Rainbow"),
    Toggle("Rainbow paint", rainbow)
        .needs(needs<Vehicle::partNeeds>)
        .about("The vehicle you drive changes colour all the time; it keeps the last one"),
    Number("Rainbow speed", rainbowSpeed, speedRange).partOf(rainbow).about("How fast the colours change"),
};

} // namespace

bool maxPerformance;

void paintRandomly(const Vehicle &vehicle) {
    fitAll(vehicle, paintLayers, paintColours[randomBelow(paintColours.size())].parts);
}

void customise(const Vehicle &vehicle) {
    const List<const VehiclePart> fitting = vehicle.fittingParts(partRoom);
    for (const PartSlot slot : styleSlots) {
        vehicle.fit(randomPart(fitting, slot));
    }
    fitAll(vehicle, performanceSlots, bestParts);
    paintRandomly(vehicle);
}

void paintRainbow(const Vehicle &vehicle, uint32_t step) {
    fitAll(vehicle, paintLayers, paintColours[static_cast<int32_t>(step % PaintColour::rainbow)].parts);
}

void maxOut(const Vehicle &vehicle) {
    fitAll(vehicle, performanceSlots, bestParts);
    fitAll(vehicle, finishLayers, paintFinishes[PaintFinish::chrome].parts);
}

void maxOutNearby() {
    constexpr float radius = 40.0F; /* metres */
    eachNear(EntityKind::Vehicle, radius, [](const Entity &entity) { maxOut(entity.asVehicle()); });
}

const Feature tuningFeature = {.settings = settings, .frame = frame};

const Page paintPage = {.title = "Paint", .items = items, .opened = openPages, .hasFixedRows = true};
