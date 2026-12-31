#include "vehicle/dashboard.hpp"

#include "vehicle/gearbox.hpp"

#include "common/entity_data.hpp"

using namespace ol;

namespace {

/* False for what is not a number. */
bool isBetween(float value, float least, float most) {
    return value >= least && value <= most;
}

/* --- Engine and tank ------------------------------------------------------------------------------ */

/* Where they are in what vehicle_seal gives. */
constexpr uintptr_t nitrousPlace = 0xa4;
constexpr uintptr_t nitrousRoomPlace = 0xa8; /* what the tank holds, or 0 without one */

/* One of the engines. Their speeds are in radians per second. */
struct Engine {
    uint8_t unknown1[0x34];
    float revs;
    uint8_t unknown2[0x38];
    float most;
    float idle;
};
static_assert(offsetof(Engine, revs) == 0x34 && offsetof(Engine, most) == 0x70 && offsetof(Engine, idle) == 0x74,
              "engines must match the game");

constexpr float perMinute = 60.0F / (2.0F * pi); /* from radians per second */

/* Returns the revs per minute that the engine never goes below while it is on. */
float readRevs(uintptr_t data, Dashboard &board) {
    constexpr uint32_t mostEngines = 8;
    constexpr float slowest = 50.0F; /* for the most that an engine does: that of a helicopter is 210 */
    constexpr float fastest = 3000.0F;
    if (data == 0 || !menu::values::vehicleEngines.isKnown()) {
        return 0.0F;
    }
    const uintptr_t engines = data + menu::values::vehicleEngines.get();
    const auto count = memory::read<uint32_t>(engines);
    const uintptr_t first = count > 0 && count <= mostEngines ? memory::readPointer(engines + sizeof count) : 0;
    if (first == 0) {
        return 0.0F;
    }
    const auto engine = memory::read<Engine>(first);
    if (!isBetween(engine.most, slowest, fastest) || !isBetween(engine.idle, 0.0F, engine.most * 0.7F) ||
        !isBetween(engine.revs, -1.0F, engine.most * 1.5F)) {
        return 0.0F;
    }
    board.hasRevs = true;
    board.revs = clamp(engine.revs, 0.0F, engine.most) * perMinute;
    board.most = engine.most * perMinute;
    return engine.idle * perMinute;
}

void readNitrous(const Vehicle &vehicle, uintptr_t data, Dashboard &board) {
    constexpr float mostRoom = 10000.0F;
    if (data == 0 || !menu::natives::vehicleHasNitrous.isKnown() ||
        !menu::natives::vehicleHasNitrous.call<bool>(vehicle)) {
        return;
    }
    const auto room = memory::read<float>(data + nitrousRoomPlace);
    const auto level = memory::read<float>(data + nitrousPlace);
    if (room > 0.0F && room < mostRoom && isBetween(level, 0.0F, room * 1.01F)) {
        board.hasNitrous = true;
        board.nitrous = clamp(level / room, 0.0F, 1.0F);
    }
}

/* --- Gears ---------------------------------------------------------------------------------------- */

/* The game lets no engine turn slower than its idle speed, not even an electric one, where that is what the car has at
 * 110 km/h. Below it the motor turns as fast as the wheels make it: the last gear reaches the top speed with the most
 * revs. A little above it the game is right, as wheels can spin, and in between it is some of both. */
float motorRevs(const Dashboard &board, float idle, float ratio, float part) {
    constexpr float mixed = 0.15F;                                           /* of the idle speed */
    const float turned = clamp(board.most * ratio * part, 0.0F, board.revs); /* 0 while it is off */
    return turned + ((board.revs - turned) * clamp((board.revs - idle) / (idle * mixed), 0.0F, 1.0F));
}

void readMotor(const Gearbox &box, float idle, float speed, float topSpeed, Dashboard &board) {
    constexpr float slowest = 2.0F; /* metres per second; anything else is no top speed */
    constexpr float fastest = 400.0F;
    const float ratio = box.between(box.data.gear, box.data.gears - 1);
    if (board.hasRevs && idle > 0.0F && ratio > 0.0F && isBetween(topSpeed, slowest, fastest)) {
        board.revs = motorRevs(board, idle, ratio, speed / topSpeed);
    }
}

void readGear(const Vehicle &vehicle, float idle, float speed, float topSpeed, Dashboard &board) {
    constexpr float open = 0.05F;
    constexpr float standing = 0.7F; /* metres per second */
    const Gearbox box = Gearbox::of(vehicle);
    if (!box) {
        return;
    }
    const bool isBackwards = box.isBackwards();
    board.hasGear = true;
    if (box.isElectric) {
        board.gear = isBackwards ? Dashboard::reverse : Dashboard::drive;
        readMotor(box, idle, speed, topSpeed, board);
        return;
    }
    board.gear = isBackwards ? Dashboard::reverse : box.data.gear - box.data.firstForwards + 1;
    /* The game has no neutral: it opens the clutch and stays in the first gear, or the one for backwards. */
    if (box.data.clutch < open && speed < standing && box.data.gear <= box.data.firstForwards) {
        board.gear = Dashboard::neutral;
    }
}

} // namespace

Dashboard Dashboard::of(const Vehicle &vehicle, float speed, float topSpeed) {
    Dashboard board;
    const uintptr_t data = dataOf(vehicle, menu::addresses::vehicleSeal);
    const float idle = readRevs(data, board);
    readNitrous(vehicle, data, board);
    readGear(vehicle, idle, speed, topSpeed, board);
    return board;
}
