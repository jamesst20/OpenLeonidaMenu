#include "world/world.hpp"

#include "common/picture_change.hpp"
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

/* --- Blackout -------------------------------------------------------------------------------- */

int32_t blackout;
constexpr const char *blackoutNames[] = {"Off", "City", "Everything", nullptr};
constexpr int32_t everything = 2;

/* A test of the game that is never shown. Not all of them will do: some are switched off or have a low priority. */
BorrowedChange darkness(0x68ce9624, 7);

PictureChange::Number pictureNumber(uint32_t id, float value) {
    return {.id = id, .value = value, .unknown = 0.0F};
}

/* The far lights of the city have a switch of their own. The game may turn it back, such as when it loads another part
 * of the city. */
void switchFarLights(bool out) {
    constexpr uint32_t framesBetween = 60;
    static bool applied;
    if (out != applied || (out && frameNumber() % framesBetween == 0)) {
        menu::natives::lampsOut.call(out);
        applied = out;
    }
}

constexpr const OffsetId *blackoutNeeds = needs<borrowedChangeNeeds, menu::natives::lampsOut, menu::values::pictureGlow,
                                                menu::values::pictureLamps, menu::values::pictureLights>;

void updateBlackout() {
    if (!areKnown(blackoutNeeds)) {
        return;
    }
    switchFarLights(blackout != 0);
    const auto glow = static_cast<uint32_t>(menu::values::pictureGlow.get());
    if (blackout == 0) {
        darkness.hide(pictureNumber(glow, 1.0F));
        return;
    }
    const auto lamps = static_cast<uint32_t>(menu::values::pictureLamps.get());
    const auto lights = static_cast<uint32_t>(menu::values::pictureLights.get());
    darkness.show({
        pictureNumber(glow, 0.0F),
        pictureNumber(glow + 3, 0.0F),
        pictureNumber(glow + 5, 0.0F),
        pictureNumber(lamps, 0.0F),
        pictureNumber(blackout == everything ? lights : lamps, 0.0F),
    });
}

/* --- People and traffic ---------------------------------------------------------------------- */

void init() {
    darkness.reset();
}

void frame() {
    constexpr uint32_t empFrames = 15;
    constexpr float empRadius = 100.0F; /* metres */
    static bool isEmpty;
    updateBlackout();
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
    Submenu("Sky & Physics", skyPage).about("No gravity, meteors, fireworks, a black hole and more"),
    Choice("Blackout", blackout, blackoutNames)
        .needs(blackoutNeeds)
        .about("City puts out the lights of the city, Everything all the others too"),
    Section("People & traffic"),
    Submenu("Traffic", trafficPage).icon(icons::car),
    Number("People density (%)", peoplePercent, peopleRange)
        .needs(needs<peopleDensityNeeds>)
        .about("Over 100 also raises the game's limit for people, which can cost frames"),
    Toggle("Packed streets", packedStreets)
        .needs(needs<trafficDensityNeeds, fillNeeds>)
        .about("As many cars as the game allows"),
    Submenu("Ped god mode", pedGodPage).about("Keeps other people from being hurt"),
    Toggle("Ghost town", ghostTown)
        .needs(needs<menu::natives::peopleDensity, menu::natives::streetPeopleDensity, menu::natives::scenarioDensity,
                     menu::natives::trafficDensity>)
        .about("Takes away all people and cars, and no new ones come"),
    Action("Fill the streets now", fillStreets).needs(needs<fillNeeds>).about("Brings new people and cars at once"),
    Toggle("EMP mode", emp)
        .needs(needs<nearbyNeeds, natives::vehicleStartEngine, natives::entitySetVelocity>)
        .about("Stops the engines of all vehicles within 100 m, but not yours"),
    Submenu("Clear area", clearPage).about("Removes cars, people, animals or objects around you"),
    Submenu("Doors & safes", locksPage),
    Section("Special events"),
    Submenu("Chaos & Zombies", chaosPage),
};

} // namespace

void cutEngine(const Entity &vehicle) {
    natives::vehicleStartEngine.call(vehicle, false, true, false);
}

const Feature worldFeature = {.init = init, .frame = frame};

const Page worldPage = {.title = "World Menu", .items = items};
