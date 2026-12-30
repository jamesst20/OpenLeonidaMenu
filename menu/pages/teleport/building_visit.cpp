#include "teleport/building_visit.hpp"

using namespace ol;

namespace {

/* The game's list of the insides of all buildings. */
struct InteriorList {
    uintptr_t slots;
    uint32_t stride;
    uint32_t size;
    uint32_t count;
};

struct Interior {
    uint8_t unknown1[0x10] = {};
    Vec3 turn;
    Vec3 place;
    uint8_t unknown2[0x98] = {};
    uintptr_t loaded = 0;
};

static_assert(offsetof(Interior, place) == 0x20, "the inside of a building must match the game");
static_assert(offsetof(Interior, loaded) == 0xc8, "the inside of a building must match the game");

struct RoomList {
    uintptr_t rooms;
    uint16_t count;
};

struct GameRoom {
    uint8_t unknown1[0x10] = {};
    Vec3 low;
    Vec3 high;
    uint8_t unknown2[0x40] = {};
};

static_assert(sizeof(GameRoom) == 0x70, "a room must match the game");

constexpr float middle = 1.0F; /* of a person, above the ground */

bool isFree(const Vec3 &from, const Vec3 &to) {
    RayEnd end;
    return castRay(from, to, RayKind::Solid, Player::current(), end) && !end.hit;
}

bool meets(const Vec3 &from, const Vec3 &to, Vec3 &place) {
    RayEnd end;
    if (!castRay(from, to, RayKind::Solid, Player::current(), end) || !end.hit) {
        return false;
    }
    place = end.position;
    return true;
}

/* Whether a person fits there. */
bool hasRoomFor(const Vec3 &floor) {
    constexpr float knee = 0.3F;
    constexpr float head = 1.9F;
    constexpr float side = 0.5F;
    constexpr Vec3 sides[] = {{.x = side}, {.x = -side}, {.y = side}, {.y = -side}};
    if (!isFree(floor + Vec3{.z = knee}, floor + Vec3{.z = head})) {
        return false;
    }
    const Vec3 body = floor + Vec3{.z = middle};
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Vec3 &step : sides) {
        if (!isFree(body, body + step)) {
            return false;
        }
    }
    return true;
}

} // namespace

Building Building::at(const Vec3 &place) {
    constexpr uint32_t slotShift = 8; /* the lowest bits tell an old number from a new one */
    constexpr float nearby = 1.0F;
    Building building;
    const auto number = menu::natives::interiorAt.call<int32_t>(place);
    const auto list = memory::read<InteriorList>(memory::readPointer(menu::addresses::interiors.get()));
    const uint32_t slot = static_cast<uint32_t>(number) >> slotShift;
    if (number <= 0 || list.slots == 0 || slot >= list.size) {
        return building;
    }
    const auto interior = memory::read<Interior>(list.slots + (static_cast<uintptr_t>(slot) * list.stride));
    if (interior.place.distanceSquared(place) < nearby) {
        building.number_ = number;
        building.place_ = interior.place;
        building.turn_ = interior.turn;
        building.loaded_ = interior.loaded;
    }
    return building;
}

bool Building::isLoaded() const {
    return menu::natives::interiorReady.call<int32_t>(number_) != 0;
}

FixedList<Room, Building::mostRooms> Building::largestRooms() const {
    constexpr uint64_t plan = 0x20;
    constexpr uint64_t planRooms = 0xd8;
    constexpr int32_t mostToRead = 64;
    FixedList<Room, mostRooms> largest;
    const uintptr_t list = loaded_ != 0 ? memory::readPointer(memory::readPointer(loaded_ + plan) + planRooms) : 0;
    const auto rooms = memory::read<RoomList>(list);
    /* The first one stands for the way out, and is as large as the building. */
    const int32_t end = rooms.count < mostToRead ? rooms.count : mostToRead;
    for (int32_t i = end > 1 ? 1 : 0; i < end; i++) {
        const auto read = memory::read<GameRoom>(rooms.rooms + (static_cast<uintptr_t>(i) * sizeof(GameRoom)));
        Room room = {.low = read.low, .high = read.high};
        for (Room &other : largest) {
            if (room.area() > other.area()) {
                const Room smaller = other;
                other = room;
                room = smaller;
            }
        }
        largest.add(room);
    }
    return largest;
}

Vec3 Building::toWorld(const Vec3 &inside) const {
    const auto cross = [](const Vec3 &a, const Vec3 &b) {
        return Vec3{.x = (a.y * b.z) - (a.z * b.y), .y = (a.z * b.x) - (a.x * b.z), .z = (a.x * b.y) - (a.y * b.x)};
    };
    const Vec3 twice = cross(turn_, inside) * 2.0F;
    return place_ + inside + (twice * turn_.w) + cross(turn_, twice);
}

bool BuildingVisit::start(const Vec3 &place) {
    constexpr float sceneRadius = 20.0F;
    const Player player = Player::current();
    if (isRunning_ || Player::isTeleporting() || !player.handle()) {
        return false;
    }
    isRunning_ = true;
    started_ = frameNumber();
    settled_ = 0;
    tried_ = 0;
    player_ = player;
    origin_ = player.position();
    place_ = place;
    player_.setFrozen(true);
    natives::sceneFocus.call(place_, 0, 0);
    natives::sceneLoad.call(place_, sceneRadius, 1);
    /* The game only loads a building around the player. */
    put(place_ + Vec3{.z = middle});
    return true;
}

void BuildingVisit::update() {
    constexpr uint32_t firstLook = 15;
    constexpr uint32_t mostToLoad = 300;
    constexpr uint32_t mostFrames = 600;
    constexpr uint32_t toSettle = 20; /* for the walls */
    constexpr int32_t triesPerFrame = 2;
    const uint32_t waited = frameNumber() - started_;
    if (!isRunning_ || waited < firstLook) {
        return;
    }
    if (Player::isTeleporting()) { /* it lets the player go */
        isRunning_ = false;
        return;
    }
    const Building building = Building::at(place_);
    if (building && (building.isLoaded() || waited > mostToLoad)) {
        settled_++;
    }
    for (int32_t i = 0; settled_ > toSettle && i < triesPerFrame; i++) {
        if (tryNext(building)) {
            finish(spot_ + Vec3{.z = middle});
            return;
        }
    }
    if (waited > mostFrames) {
        finish(origin_);
        showProblem("You cannot go in there right now.");
    }
}

/* One place after the other: the middle of a room first, then around it, and the largest room first. */
bool BuildingVisit::tryNext(const Building &building) {
    struct Step {
        float x, y;
    };
    constexpr float quarter = 0.25F;
    constexpr float half = 0.5F;
    constexpr Step steps[] = {
        {.x = half, .y = half},
        {.x = half + quarter, .y = half},
        {.x = half - quarter, .y = half},
        {.x = half, .y = half + quarter},
        {.x = half, .y = half - quarter},
        {.x = half + quarter, .y = half + quarter},
        {.x = half - quarter, .y = half - quarter},
        {.x = half + quarter, .y = half - quarter},
        {.x = half - quarter, .y = half + quarter},
    };
    const auto rooms = building.largestRooms();
    const int32_t places = rooms.size() * count(steps);
    if (places == 0) {
        return false;
    }
    const Search search = (tried_ / places) % 2 == 0 ? Search::BareFloor : Search::Anything;
    const int32_t place = tried_ % places;
    const Room &room = rooms[place / count(steps)];
    const Step &step = steps[place % count(steps)];
    const float x = room.low.x + ((room.high.x - room.low.x) * step.x);
    const float y = room.low.y + ((room.high.y - room.low.y) * step.y);
    const bool isFound = findSpot(building, room, x, y, search);
    tried_++;
    return isFound;
}

bool BuildingVisit::findSpot(const Building &building, const Room &room, float x, float y, Search search) {
    constexpr float overFloor = 2.0F; /* above the furniture, below the lamps */
    constexpr float underFloor = 0.5F;
    constexpr float overCeiling = 2.0F;
    constexpr float evenness = 0.35F;
    const float half = (room.low.z + room.high.z) / 2.0F;
    const bool isHigh = room.low.z + overFloor < room.high.z;
    const float top = search == Search::BareFloor && isHigh ? room.low.z + overFloor : half;
    Vec3 floor;
    if (!meets(building.toWorld({.x = x, .y = y, .z = top}),
               building.toWorld({.x = x, .y = y, .z = room.low.z - underFloor}), floor)) {
        return false;
    }
    if (search == Search::BareFloor) {
        const float expected = building.toWorld({.x = x, .y = y, .z = room.low.z}).z;
        const Vec3 above = building.toWorld({.x = x, .y = y, .z = room.high.z + overCeiling});
        const bool isBare = __builtin_fabsf(floor.z - expected) <= evenness;
        Vec3 ceiling;
        if (!isBare || !meets(floor + Vec3{.z = middle}, above, ceiling)) {
            return false;
        }
    }
    if (!hasRoomFor(floor)) {
        return false;
    }
    spot_ = floor;
    return true;
}

void BuildingVisit::finish(const Vec3 &target) {
    put(target);
    cancel();
}

void BuildingVisit::put(const Vec3 &place) const {
    const Vec3 forward = player_.forward();
    natives::entitySetPosition.call(player_, place, headingOf(forward.x, forward.y), 0, 0, 0, 0);
}

void BuildingVisit::cancel() {
    if (!isRunning_) {
        return;
    }
    if (player_) {
        player_.setFrozen(false);
    }
    natives::sceneStop.call();
    natives::focusClear.call();
    isRunning_ = false;
}
