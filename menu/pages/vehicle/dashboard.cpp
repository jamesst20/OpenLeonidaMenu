#include "vehicle/dashboard.hpp"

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

/* How the game's list of all gearboxes starts. */
struct GearboxList {
    uintptr_t entries;
    uint32_t entrySize;
    uint32_t room;
    uint32_t used;
};

/* An entry of it. The first gears drive backwards. */
struct Gearbox {
    uint8_t unknown1[8];
    uintptr_t owner;     /* the vehicle, or 0 for a free entry; the game keeps flags in its lowest bits */
    uint8_t unknown2[8]; /* the vehicle again, which stays there when the entry is free */
    uintptr_t handling;  /* the part with the gears */
    uint8_t unknown3[0x48];
    float clutch; /* 1 when it holds, 0 when it is open */
    uint8_t unknown4[0x28];
    float ratio; /* below 0 for backwards */
    uint8_t unknown5[0x3c];
    int32_t gear;
    uint8_t unknown6[0xc];
    int32_t gears; /* with those for backwards */
    uint8_t unknown7[0x10];
    int32_t firstForwards;
    uint8_t unknown8[0xc];
};
static_assert(offsetof(Gearbox, owner) == 0x8 && offsetof(Gearbox, clutch) == 0x68 &&
                  offsetof(Gearbox, ratio) == 0x94 && offsetof(Gearbox, gear) == 0xd4 &&
                  offsetof(Gearbox, gears) == 0xe4 && offsetof(Gearbox, firstForwards) == 0xf8 &&
                  sizeof(Gearbox) == 0x108,
              "gearboxes must match the game");

/* The part of the handling with the gears. The game has the flag for electric cars, golf carts and mobility scooters,
 * and not for the petrol ones with a single gear. */
struct GearHandling {
    uint8_t unknown1[0xb5];
    uint8_t isElectric;
    uint8_t unknown2[2];
    uint32_t ratios[2]; /* a pointer to one for each gear, below 0 for backwards */
};
static_assert(offsetof(GearHandling, isElectric) == 0xb5 && offsetof(GearHandling, ratios) == 0xb8,
              "the handling must match the game");

/* Remembers which one the last vehicle has, as there is room for 300. */
class GearboxFinder {
  public:
    /* Or 0. */
    uintptr_t find(uintptr_t vehicle) {
        constexpr uint32_t framesBetween = 30; /* a new vehicle may not have one yet */
        const GearboxList list = currentList();
        const bool isSame = vehicle == vehicle_;
        if (isSame && place_ < list.room && ownerOf(list, place_) == vehicle) {
            return addressOf(list, place_);
        }
        if (isSame && place_ == none && frameNumber() - frame_ < framesBetween) {
            return 0;
        }
        vehicle_ = vehicle;
        frame_ = frameNumber();
        place_ = search(list, vehicle);
        return place_ != none ? addressOf(list, place_) : 0;
    }

  private:
    static constexpr uint32_t none = UINT32_MAX;

    /* Without room when it does not fit. The game makes another one when a save is loaded. */
    static GearboxList currentList() {
        constexpr uint32_t mostRoom = 2000;
        const uintptr_t address = memory::readPointer(menu::addresses::gearboxList.get());
        const auto list = address != 0 ? memory::read<GearboxList>(address) : GearboxList{};
        const bool fits = list.entrySize == sizeof(Gearbox) && list.room <= mostRoom && list.used <= list.room &&
                          memory::isReadable(list.entries, static_cast<size_t>(list.room) * sizeof(Gearbox));
        return fits ? list : GearboxList{};
    }

    static uintptr_t addressOf(const GearboxList &list, uint32_t place) {
        return list.entries + (static_cast<uintptr_t>(place) * sizeof(Gearbox));
    }

    static uintptr_t ownerOf(const GearboxList &list, uint32_t place) {
        constexpr uintptr_t flags = 0xf;
        return memory::read<uintptr_t>(addressOf(list, place) + offsetof(Gearbox, owner)) & ~flags;
    }

    static uint32_t search(const GearboxList &list, uintptr_t vehicle) {
        for (uint32_t i = 0; i < list.room; i++) {
            if (ownerOf(list, i) == vehicle) {
                return i;
            }
        }
        return none;
    }

    uintptr_t vehicle_ = 0;
    uint32_t place_ = none;
    uint32_t frame_ = 0;
};

GearboxFinder finder;

bool isForRoads(const Vehicle &vehicle) {
    const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(vehicle.model()));
    return !info || (info->kind < VehicleKind::Boat && info->kind != VehicleKind::Bicycle);
}

/* How much faster the engine turns than in the last gear, or 0. */
float ratioOf(const Gearbox &box) {
    constexpr float least = 0.05F;
    constexpr float most = 50.0F;
    const uintptr_t ratios = memory::readPointer(box.handling + offsetof(GearHandling, ratios));
    if (ratios == 0) {
        return 0.0F;
    }
    const auto ratioIn = [ratios](int32_t gear) {
        return memory::read<float>(ratios + (static_cast<uintptr_t>(gear) * sizeof(float)));
    };
    const float now = ratioIn(box.gear);
    const float last = ratioIn(box.gears - 1);
    const float ratio = (now < 0.0F ? -now : now) / last;
    return isBetween(last, least, most) && isBetween(ratio, least, most) ? ratio : 0.0F;
}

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
    const float ratio = ratioOf(box);
    if (board.hasRevs && idle > 0.0F && ratio > 0.0F && isBetween(topSpeed, slowest, fastest)) {
        board.revs = motorRevs(board, idle, ratio, speed / topSpeed);
    }
}

/* What the game has for the vehicle, or one without gears when it does not fit together. */
Gearbox gearboxOf(const Vehicle &vehicle) {
    constexpr int32_t mostGears = 16;
    const uintptr_t object = vehicle.object();
    if (object == 0 || !menu::addresses::gearboxList.isKnown() || !menu::addresses::handlingGears.isKnown() ||
        !isForRoads(vehicle)) {
        return {};
    }
    const uintptr_t place = finder.find(object);
    const auto box = place != 0 ? memory::read<Gearbox>(place) : Gearbox{};
    if (memory::readPointer(box.handling) != menu::addresses::handlingGears.get()) {
        return {};
    }
    if (box.firstForwards < 0 || box.firstForwards > 2 || box.gears > mostGears || box.gear < 0 ||
        box.gear >= box.gears || !isBetween(box.clutch, 0.0F, 1.01F)) {
        return {};
    }
    const float ratio = box.gear < box.firstForwards ? -box.ratio : box.ratio;
    return ratio >= 0.0F ? box : Gearbox{};
}

void readGear(const Vehicle &vehicle, float idle, float speed, float topSpeed, Dashboard &board) {
    constexpr float open = 0.05F;
    constexpr float standing = 0.7F; /* metres per second */
    const Gearbox box = gearboxOf(vehicle);
    const int32_t forwards = box.gears - box.firstForwards;
    const bool isElectric =
        forwards > 0 && memory::read<uint8_t>(box.handling + offsetof(GearHandling, isElectric)) == 1;
    if (forwards < (isElectric ? 1 : 2)) {
        return;
    }
    const bool isBackwards = box.gear < box.firstForwards;
    board.hasGear = true;
    if (isElectric) {
        board.gear = isBackwards ? Dashboard::reverse : Dashboard::drive;
        readMotor(box, idle, speed, topSpeed, board);
        return;
    }
    board.gear = isBackwards ? Dashboard::reverse : box.gear - box.firstForwards + 1;
    /* The game has no neutral: it opens the clutch and stays in the first gear, or the one for backwards. */
    if (box.clutch < open && speed < standing && box.gear <= box.firstForwards) {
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
