#include "vehicle/owned.hpp"

#include "common/entity_name.hpp"
#include "common/game_marks.hpp"
#include "teleport/teleport.hpp"

using namespace ol;

namespace {

/* --- What the game knows --------------------------------------------------------------------- */

struct OwnedList {
    uintptr_t vehicles;
    uint32_t stride;
    uint32_t room;
    uint32_t count;
};

struct OwnedData {
    uint8_t unknown1[0x38];
    uintptr_t definition;
    uint8_t unknown2[0x18];
    uint32_t user;
    uint32_t id;
    uint8_t unknown3[0x10];
    uint32_t garage; /* or 0 while it is in none */
    uint8_t unknown4[0x14];
};

static_assert(offsetof(OwnedData, garage) == 0x70, "owned vehicles must match the game");
static_assert(sizeof(OwnedData) == 0x88, "owned vehicles must match the game");

constexpr uintptr_t definitionName = 0x8;
constexpr uint32_t jason = 0x072b3ff4;
constexpr uint32_t lucia = 0xd058819f;
constexpr uint32_t nobody = 0xffffffff; /* the user of one that the player has lost */

/* Where the memory of the game's scripts is. */
struct ScriptMemory {
    uintptr_t start;
    uint8_t unknown[0x30];
    uint64_t size;
};

/* What a script knows about a vehicle that Jason or Lucia uses, also while it is far away. */
struct UsedVehicle {
    uint32_t user = 0;
    uint32_t unknown1[2] = {};
    uint32_t id = 0;
    uint8_t unknown2[0x90] = {};
    Vec3 position;
};

static_assert(offsetof(ScriptMemory, size) == 0x38, "the memory of scripts must match the game");
static_assert(offsetof(UsedVehicle, position) == 0xa0, "used vehicles must match the game");

const VehicleInfo *infoOf(const OwnedVehicle &vehicle) {
    for (const VehicleInfo &info : allVehicles()) {
        if (vehicle.nameKey != 0 && info.textKey == vehicle.nameKey) {
            return &info;
        }
    }
    return nullptr;
}

/* --- Those on the map ------------------------------------------------------------------------ */

struct MarkedVehicle {
    GameMark mark;
    OwnedVehicle vehicle; /* with id 0 when the game does not say which one it is */
    char label[64] = "";
};

constexpr int32_t mostOnMap = 16;

int32_t wayChoice;
constexpr const char *wayNames[] = {"Go to it", "Bring it to me", nullptr};

FixedList<MarkedVehicle, mostOnMap> marked;
FixedList<Item, 4 + mostOnMap + OwnedVehicle::most> rows;

void giveToItsMark(const OwnedVehicle &vehicle, const Vec3 &position) {
    constexpr float reach = 10.0F; /* metres */
    for (MarkedVehicle &each : marked) {
        if (each.vehicle.id == 0 && each.mark.position.distanceSquared(position) <= reach * reach) {
            each.vehicle = vehicle;
            return;
        }
    }
}

/* The scripts keep no list of the vehicles, so this goes through all of their memory: only when the page opens. */
void findWhichIsWhich() {
    constexpr uint64_t mostMemory = 0x4000000;
    constexpr uint32_t idShift = 32;
    static uint64_t words[0x800];
    const auto owned = ownedVehicles();
    const auto memory = memory::read<ScriptMemory>(menu::addresses::scriptMemory.get());
    if (memory.size > mostMemory) {
        return;
    }
    uint64_t before = 0;
    for (uint64_t at = 0; at + sizeof words <= memory.size; at += sizeof words) {
        if (!memory::readBytes(memory.start + at, words, sizeof words)) {
            return;
        }
        for (uint64_t i = 0; i < count(words); i++) {
            const uint64_t user = before;
            before = words[i];
            if (user != jason && user != lucia) {
                continue;
            }
            for (const OwnedVehicle &vehicle : owned) {
                if (vehicle.user == user && words[i] >> idShift == vehicle.id) {
                    const uintptr_t start = memory.start + at + (i * sizeof words[0]) - sizeof words[0];
                    giveToItsMark(vehicle, memory::read<UsedVehicle>(start).position);
                }
            }
        }
    }
}

/* The closest one there, of the right model when that is known. None while it is far away, as it is not in the world.
 */
Vehicle vehicleAt(const MarkedVehicle &marked) {
    constexpr float reach = 4.0F; /* metres */
    const VehicleInfo *const info = infoOf(marked.vehicle);
    float closest = reach * reach;
    Vehicle found;
    for (const uintptr_t object : EntityList(EntityKind::Vehicle)) {
        const float distance = marked.mark.position.distanceSquared(objectPosition(object));
        const Vehicle vehicle = Entity::of(object).asVehicle();
        if (distance <= closest && (!info || static_cast<VehicleModel>(vehicle.model()) == info->model)) {
            closest = distance;
            found = vehicle;
        }
    }
    return found;
}

void bring(const Vehicle &vehicle) {
    constexpr float distance = 5.0F; /* metres */
    constexpr Vec3 above = {.z = 1.0F};
    const Player player = Player::current();
    if (!vehicle) {
        showProblem("It is too far away to bring. Go to it instead.");
    } else if (player.vehicle() != vehicle) {
        vehicle.setPosition(alongGround(player.position(), player.forward().horizontal() * distance) + above);
        vehicle.putOnGround();
    }
}

void use(const Item &row) {
    MarkedVehicle chosen = row.context<MarkedVehicle>();
    chosen.mark = GameMarks().find(chosen.mark.number);
    if (!chosen.mark) {
        showProblem("It is not on the map any more.");
    } else if (wayChoice == 0) {
        constexpr Vec3 beside = {.x = 3.0F};
        teleportToMark(chosen.mark.position + beside);
    } else {
        bring(vehicleAt(chosen));
    }
}

void writeLabel(MarkedVehicle &marked) {
    TextWriter label(marked.label);
    if (const char *const name = nameOf(marked.vehicle)) {
        label.append(name, marked.vehicle.user == lucia ? " (Lucia)" : " (Jason)");
    } else if (const Vehicle vehicle = vehicleAt(marked)) {
        writeEntityName(label, vehicle);
    } else {
        const char *const kind = gameText(marked.mark.name);
        label.append(kind ? kind : "Vehicle");
    }
    const float distance = Player::current().position().distance(marked.mark.position);
    label.append(", ", static_cast<int32_t>(distance), " m");
}

void addThoseOnMap() {
    marked.clear();
    for (const GameMark &mark : GameMarks()) {
        if (mark.style == markStyles::personalVehicle && marked.size() < mostOnMap) {
            marked.add({.mark = mark});
        }
    }
    if (marked.size() == 0) {
        rows.add(Info("The map shows none", nullptr));
        return;
    }
    findWhichIsWhich();
    for (MarkedVehicle &each : marked) {
        writeLabel(each);
        rows.add(Action(each.label, use).with(&each));
    }
}

/* While the page is on the screen, the player and the vehicles move on. */
void refresh() {
    constexpr uint32_t framesBetween = 15;
    const Item *const selected = selectedItem();
    if (selected < rows.begin() || selected >= rows.end() || frameNumber() % framesBetween != 0) {
        return;
    }
    const GameMarks now;
    for (MarkedVehicle &each : marked) {
        if (const GameMark mark = now.find(each.mark.number)) {
            each.mark = mark;
            writeLabel(each);
        }
    }
}

void addThoseInGarage() {
    bool isEmpty = true;
    for (const OwnedVehicle &vehicle : ownedVehicles()) {
        const char *const name = vehicle.isInGarage ? nameOf(vehicle) : nullptr;
        if (name) {
            rows.add(Info(name, nullptr));
            isEmpty = false;
        }
    }
    if (isEmpty) {
        rows.add(Info("The garage is empty", nullptr));
    }
}

void open(const Page & /*page*/) {
    rows.clear();
    rows.add(Choice("When I pick one", wayChoice, wayNames).about("What happens with the vehicle you choose below"));
    rows.add(Section("On the map"));
    addThoseOnMap();
    rows.add(Section("In the garage"));
    addThoseInGarage();
    ownedVehiclesPage.items = rows;
}

} // namespace

FixedList<OwnedVehicle, OwnedVehicle::most> ownedVehicles() {
    FixedList<OwnedVehicle, OwnedVehicle::most> owned;
    const auto list = memory::read<OwnedList>(memory::readPointer(menu::addresses::ownedVehicles.get()));
    if (list.vehicles == 0 || list.stride != sizeof(OwnedData) || list.count > list.room) {
        return owned;
    }
    for (uint32_t i = 0; i < list.count; i++) {
        const auto data = memory::read<OwnedData>(list.vehicles + (i * sizeof(OwnedData)));
        if (data.id != 0 && data.user != nobody) {
            owned.add({
                .id = data.id,
                .nameKey = memory::read<uint32_t>(data.definition + definitionName),
                .user = data.user,
                .isInGarage = data.garage != 0,
            });
        }
    }
    return owned;
}

const char *nameOf(const OwnedVehicle &vehicle) {
    const VehicleInfo *const info = infoOf(vehicle);
    return info ? nameOf(*info) : gameText(vehicle.nameKey);
}

Page ownedVehiclesPage = {.title = "Owned in the game", .opened = open};

const Feature ownedVehiclesFeature = {.frame = refresh};
