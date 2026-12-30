#include "vehicle/vehicle.hpp"

#include "common/lowest_is.hpp"
#include "vehicle/crowd.hpp"
#include "vehicle/diving.hpp"
#include "vehicle/handling.hpp"
#include "vehicle/instrument.hpp"
#include "vehicle/plane_flight.hpp"
#include "vehicle/speedometer.hpp"

using namespace ol;

namespace {

/* The height of the middle of a vehicle while its wheels are on the ground, at most. */
constexpr float onGround = 1.5F;
constexpr Vec3 up = {.z = 1.0F};

bool endlessNitro; /* of the vehicle itself */
bool extraBoost;   /* of the menu, for any vehicle */
bool endlessBoost;
bool jump;
bool flying;
int32_t flyingStyle;
int32_t flyingSpeed; /* km/h */
int32_t throttleSpeed;
bool stickToGround;
int32_t gravityChoice;
bool slowJumps;
bool airDrive;
bool waterDrive;
bool seaFloorDrive;
Diving diving;
int32_t lift;

constexpr const OffsetId *nitrousNeeds = needs<menu::natives::vehicleHasNitrous, menu::natives::vehicleSetNitrous>;

constexpr const char *flyingNames[] = {"Like a plane", "Where you look", nullptr};
constexpr int32_t likePlane = 0;

constexpr const char *gravityNames[] = {"Normal", "Moon", "Mars", "Low", "Heavy", nullptr};
constexpr float gravities[] = {1.0F, 0.165F, 0.378F, 0.5F, 2.0F};
static_assert(count(gravityNames) == count(gravities) + 1, "one name for each gravity");

void boost() {
    constexpr float speed = 20.0F; /* metres per second */
    if (const Vehicle vehicle = Player::current().vehicle()) {
        vehicle.push(vehicle.forward(), speed);
    } else {
        showProblem("Get in a vehicle first.");
    }
}

/* A push of the menu, which comes on top of the nitrous that a vehicle has of its own. */
void useExtraBoost(const Vehicle &vehicle) {
    constexpr float power = 30.0F; /* metres per second, in each second */
    constexpr float lasts = 4.0F;  /* seconds */
    constexpr float refill = 12.0F;
    static float left = lasts;
    const float seconds = frameSeconds();
    if (endlessBoost) {
        left = lasts;
    }
    if (!padInput().isHeld(buttons::l3)) {
        left = clamp(left + (seconds * lasts / refill), 0.0F, lasts);
    } else if (left > 0.0F) {
        left -= seconds;
        vehicle.push(vehicle.forward(), power * seconds);
    }
}

/* The tank that a vehicle has from the game or from its parts. The game does the rest, so this never pushes. */
void refillNitrous(const Vehicle &vehicle) {
    if (menu::natives::vehicleHasNitrous.call<bool>(vehicle)) {
        menu::natives::vehicleSetNitrous.call(vehicle, 1.0F);
    }
}

/* Turns the velocity to where the camera looks while it gets faster. The camera behind a vehicle always looks a
 * bit down, so this aims higher. */
void fly(const Vehicle &vehicle) {
    constexpr float power = 40.0F;
    constexpr Vec3 higher = {.z = 0.25F};
    const Vec3 forward = cameraForward() + higher;
    const float most = static_cast<float>(flyingSpeed) / kmh;
    const float now = clamp(vehicle.velocity().dot(forward), 0.0F, most);
    vehicle.setVelocity(forward * clamp(now + (power * frameSeconds()), 0.0F, most));
}

/* Faster than the engine alone, while R2 is held. */
void helpThrottle(const Vehicle &vehicle) {
    constexpr float power = 15.0F;
    const float speed = vehicle.velocity().horizontalLength() * kmh;
    if (padInput().isHeld(buttons::r2) && speed < static_cast<float>(throttleSpeed)) {
        vehicle.push(vehicle.forward(), power * frameSeconds());
    }
}

void pushDown(const Vehicle &vehicle) {
    constexpr float power = 25.0F;
    constexpr float highest = 4.0F; /* metres */
    const float height = vehicle.height();
    if (height > onGround && height < highest) {
        vehicle.push(up, -power * frameSeconds());
    }
}

/* Wheels do nothing up there, so the buttons work on the vehicle itself. */
void driveAt(const Vehicle &vehicle, float height) {
    constexpr float power = 15.0F;
    constexpr float follow = 2.0F;    /* how fast it gets back to its height, for each metre it is off */
    constexpr float turnSpeed = 1.2F; /* radians per second */
    constexpr float deadZone = 12.0F;
    constexpr float stickMost = 127.0F;
    const Input &input = padInput();
    const Vec3 nose = vehicle.forward();
    const Vec3 forward = nose.horizontal().normalized();
    const Vec3 now = vehicle.velocity();
    float speed = now.dot(forward);
    if (input.isHeld(buttons::r2)) {
        speed += power * frameSeconds();
    }
    if (input.isHeld(buttons::l2)) {
        speed -= power * frameSeconds();
    }
    Vec3 velocity = forward * speed;
    velocity.z = (height - vehicle.position().z) * follow;
    vehicle.setVelocity(velocity);

    const auto stick = static_cast<float>(input.leftStick.x);
    const bool isTurning = stick > deadZone || stick < -deadZone;
    const float turn = isTurning ? stick / stickMost * turnSpeed : 0.0F;
    vehicle.setSpin(-nose.z, vehicle.right().z, -turn);
}

Vehicle inAir; /* the one that keeps its height */

/* Keeps the height it had when it started, or floats on top of water. Returns false for a normal drive. */
bool driveWithoutGround(const Vehicle &vehicle) {
    constexpr float waterReach = 1.2F;  /* above the water: higher is on a bridge or in the air */
    constexpr float floatHeight = 0.6F; /* of the middle of the vehicle */
    static float startHeight;
    const Vec3 position = vehicle.position();
    if (airDrive) {
        if (vehicle != inAir) {
            startHeight = position.z;
            inAir = vehicle;
        }
        driveAt(vehicle, startHeight + static_cast<float>(lift));
        return true;
    }
    inAir = {};
    float water = 0.0F;
    if (waterDrive && surfaceBelow(position, water) && position.z < water + waterReach) {
        driveAt(vehicle, water + floatHeight);
        return true;
    }
    return false;
}

void changeJump(const Vehicle &vehicle) {
    constexpr float slowHeight = 2.5F; /* metres */
    if (slowJumps && vehicle.height() > slowHeight) {
        World::slowDown(0.5F);
    }
    if (stickToGround) {
        pushDown(vehicle);
    }
    if (gravityChoice != 0 && vehicle.height() > onGround) {
        vehicle.push(up, (1.0F - gravities[gravityChoice]) * gravity * frameSeconds());
    }
}

void updateDiving() {
    const Player player = Player::current();
    const Vehicle vehicle = seaFloorDrive ? player.vehicle() : Vehicle();
    const VehicleInfo *info = infoOf(static_cast<VehicleModel>(vehicle.model()));
    diving.update(player, info && info->kind == VehicleKind::Boat ? Vehicle() : vehicle);
}

/* Returns false while it drives as always. */
bool flyAlong(const Vehicle &vehicle) {
    if (flyingStyle == likePlane) {
        return planeFlight::update(vehicle, static_cast<float>(flyingSpeed) / kmh);
    }
    if (!padInput().isHeld(buttons::r1)) {
        return false;
    }
    fly(vehicle);
    return true;
}

void drive() {
    constexpr float jumpSpeed = 8.0F; /* metres per second */
    const bool isAnyOn = endlessNitro || extraBoost || jump || flying || throttleSpeed != 0 || stickToGround ||
                         gravityChoice != 0 || slowJumps || airDrive || waterDrive;
    const Vehicle vehicle = isAnyOn ? Player::current().vehicle() : Vehicle();
    if (!vehicle || !flying || flyingStyle != likePlane) {
        planeFlight::end();
    }
    if (!vehicle) {
        return;
    }
    if (endlessNitro && areKnown(nitrousNeeds)) {
        refillNitrous(vehicle);
    }
    if (extraBoost) {
        useExtraBoost(vehicle);
    }
    if (jump && padInput().isPressed(buttons::l3) && vehicle.height() < onGround) {
        vehicle.push(up, jumpSpeed);
    }
    if (throttleSpeed != 0 && !planeFlight::isFlying()) {
        helpThrottle(vehicle);
    }
    if (flying && flyAlong(vehicle)) {
        inAir = {};
    } else if (!driveWithoutGround(vehicle)) {
        changeJump(vehicle);
    }
}

void frame() {
    speedometer::draw();
    crowd::update();
    updateDiving();
    drive();
}

constexpr IntRange flyingRange = {.min = 50, .max = 500, .step = 25, .initial = 200};
constexpr IntRange throttleRange = {.min = 0, .max = 2000, .step = 50, .initial = 0};
constexpr IntRange liftRange = {.min = 0, .max = 50, .step = 1, .initial = 3};

const Setting settings[] = {
    {"endless_nitro", endlessNitro, false},
    {"nitro", extraBoost, false}, /* as earlier versions saved it */
    {"endless_boost", endlessBoost, false},
    {"vehicle_jump", jump, false},
    {"flying_car", flying, false},
    {"flying_style", flyingStyle, flyingNames, likePlane},
    {"flying_speed", flyingSpeed, flyingRange},
    {"throttle_boost", throttleSpeed, throttleRange},
    {"stick_to_ground", stickToGround, false},
    {"vehicle_gravity", gravityChoice, gravityNames, 0},
    {"lift_car", lift, liftRange},
    {"slow_jumps", slowJumps, false},
    {"drive_on_water", waterDrive, false},
    {"drive_under_water", seaFloorDrive, false},
    {"speedometer", speedometer::unit, speedometer::unitNames, 0},
    {"speedometer_place", speedometer::place, speedometer::placeNames, 0},
    {"speedometer_height", speedometer::height, speedometer::heights},
    {"speedometer_style", speedometer::style, speedometer::styleNames, 0},
    {"speedometer_size", speedometer::size, speedometer::sizeNames, speedometer::normalSize},
    {"speedometer_colours", speedometer::colours, speedometer::colourNames, 0},
};

constexpr const OffsetId *speedNeeds = needs<Entity::velocityNeeds>;

constexpr Item speedItems[] = {
    Toggle("No speed limit", noSpeedCap)
        .foundBy("cap")
        .needs(needs<handlingNeeds>)
        .about("Goes over the 540 km/h (335 mph) that the game allows, if there is enough power"),
    Number("Boost up to", throttleSpeed, throttleRange, " km/h")
        .shows(lowestIs<"Off">)
        .needs(speedNeeds)
        .about("Hold R2 to get faster than the engine alone, up to this speed"),
};

constexpr Item stickToGroundItems[] = {
    Toggle("Stick to the ground", stickToGround)
        .needs(speedNeeds)
        .about("Pushes the vehicle down when it leaves the road"),
};

constexpr Item boostItems[] = {
    Toggle("Infinite nitro", endlessNitro)
        .foundBy("nitrous")
        .needs(nitrousNeeds)
        .about("The vehicle's own nitrous stays full; Max performance gives it some if it has none"),
    Toggle("Extra boost", extraBoost)
        .id("nitro")
        .foundBy("nitro nitrous")
        .needs(speedNeeds)
        .about("L3 pushes any vehicle for 4 seconds, on top of its own nitrous; full again after 12"),
    Toggle("Endless extra boost", endlessBoost)
        .partOf(extraBoost)
        .needs(speedNeeds)
        .about("Hold L3 for as long as you like"),
    Action("Boost now", boost).needs(speedNeeds).about("One push forward"),
    Toggle("Jump", jump).needs(speedNeeds).about("Press L3 while the wheels are on the ground"),
    Toggle("Flying vehicle", flying)
        .foundBy("car plane")
        .needs(needs<planeFlight::needed>)
        .about("Drive fast and pull the left stick back to take off like a plane"),
    Choice("How it flies", flyingStyle, flyingNames)
        .partOf(flying)
        .about("Plane: R2 faster, L2 slower, L1 and R1 turn. Where you look: hold R1"),
    Number("Flying top speed", flyingSpeed, flyingRange, " km/h")
        .partOf(flying)
        .needs(speedNeeds)
        .about("How fast it flies; a plane gets faster than that in a dive"),
    Toggle("Drive in the air", airDrive)
        .needs(needs<Entity::velocityNeeds, natives::entitySpin>)
        .about("The vehicle stays at its height; R2 and L2 drive, the left stick turns"),
    Number("Height in the air", lift, liftRange, " m")
        .partOf(airDrive)
        .about("How far above the place where you started"),
    Toggle("Drive on water", waterDrive)
        .needs(needs<Entity::velocityNeeds, natives::entitySpin, natives::surfaceHeight>)
        .about("The vehicle floats; R2 and L2 drive, the left stick turns"),
    Toggle("Drive under water", seaFloorDrive)
        .needs(needs<divingNeeds>)
        .about("The vehicle drives on the bottom, and you do not run out of air"),
    Choice("Vehicle gravity", gravityChoice, gravityNames)
        .foundBy("car")
        .needs(speedNeeds)
        .about("How fast your vehicle falls when it is in the air"),
    Toggle("Slow motion jumps", slowJumps)
        .needs(needs<World::slowMotionNeeds, natives::entityHeight>)
        .about("Slows the game down while your vehicle is in the air"),
};

constexpr Item speedometerItems[] = {
    Choice("Speedometer", speedometer::unit, speedometer::unitNames)
        .needs(needs<natives::entityVelocity>)
        .about("Shows how fast you drive on the screen"),
    Choice("Speedometer style", speedometer::style, speedometer::styleNames)
        .partOf([] { return speedometer::unit != 0; })
        .about("As text, or drawn with the engine, the gear and the nitro of your vehicle"),
    Choice("Speedometer position", speedometer::place, speedometer::placeNames)
        .partOf([] { return speedometer::unit != 0; })
        .about("Where on the screen it stands"),
    Number("Speedometer height", speedometer::height, speedometer::heights)
        .partOf([] { return speedometer::unit != 0; })
        .about("Moves it up or down from there"),
    Choice("Speedometer size", speedometer::size, speedometer::sizeNames)
        .partOf([] { return speedometer::unit != 0 && speedometer::style != 0; })
        .about("How large it is drawn"),
    Choice("Speedometer colours", speedometer::colours, speedometer::colourNames)
        .partOf([] { return speedometer::unit != 0 && speedometer::style != 0; })
        .about("Those of the style, those of the selected row in this menu, or pink to amber"),
};

constexpr Item crowdItems[] = {
    Toggle("Drive through vehicles", crowd::noContact)
        .foundBy("no contact collision cars")
        .needs(needs<noContactNeeds>)
        .about("You do not crash into other vehicles, but pass through them"),
    Toggle("Magnet", crowd::magnet).needs(needs<crowdNeeds>).about("Vehicles within 50 m come to yours"),
    Toggle("Pinball", crowd::pinball).needs(needs<crowdNeeds>).about("Vehicles near you bounce away while you drive"),
};

} // namespace

const Feature drivingFeature = {
    .settings = settings,
    .init =
        [] {
            crowd::reset();
            speedometer::reset();
        },
    .frame = frame,
    .render = instrument::render,
    .hudGone = instrument::hudGone,
    .leaveHud = instrument::leaveHud,
};

const Rows speedRows = speedItems;
const Rows stickToGroundRows = stickToGroundItems;
const Rows boostRows = boostItems;
const Rows speedometerRows = speedometerItems;
const Rows crowdRows = crowdItems;
