#include "vehicle/owned.hpp"

#include "common/bring_vehicle.hpp"
#include "common/entity_name.hpp"
#include "common/game_marks.hpp"
#include "common/script_memory.hpp"
#include "teleport/teleport.hpp"
#include "vehicle/delivery.hpp"
#include "vehicle/fetch.hpp"
#include "vehicle/keep_vehicle.hpp"
#include "vehicle/vehicle_card.hpp"

using namespace ol;

namespace {

/* --- What the game knows --------------------------------------------------------------------- */

struct OwnedList {
    uintptr_t vehicles;
    uint32_t stride;
    uint32_t room;
    uint32_t count;
    uint32_t unknown[3];
    uintptr_t places; /* what is in use: one Place for each vehicle that there is room for */
};

/* The vehicle that was in a free place is still to be seen there. */
struct Place {
    uint16_t nextFree; /* or inUse */
    uint16_t timesUsed;
};

constexpr uint16_t inUse = 0xffff;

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
static_assert(offsetof(OwnedList, places) == 0x20, "owned vehicles must match the game");
static_assert(sizeof(OwnedData) == 0x88, "owned vehicles must match the game");

constexpr uintptr_t definitionName = 0x8;
constexpr uint32_t jason = 0x072b3ff4;
constexpr uint32_t lucia = 0xd058819f;
constexpr uint32_t nobody = 0xffffffff; /* the user of one that the player has lost */

/* What a script knows about a vehicle that Jason or Lucia uses, also while it is far away. */
struct UsedVehicle {
    uint32_t user = 0;
    uint32_t unknown1[2] = {};
    uint32_t id = 0;
    uint8_t unknown2[0x90] = {};
    Vec3 position;
};

static_assert(offsetof(UsedVehicle, position) == 0xa0, "used vehicles must match the game");

OwnedList readList() {
    return memory::read<OwnedList>(memory::readPointer(menu::addresses::ownedVehicles.get()));
}

bool isAsExpected(const OwnedList &list) {
    return list.vehicles != 0 && list.places != 0 && list.stride == sizeof(OwnedData) && list.count <= list.room;
}

const VehicleInfo *infoOf(const OwnedVehicle &vehicle) {
    for (const VehicleInfo &info : allVehicles()) {
        if (vehicle.nameKey != 0 && info.textKey == vehicle.nameKey) {
            return &info;
        }
    }
    return nullptr;
}

/* --- Those on the map ------------------------------------------------------------------------ */

enum Way : uint8_t { Bring, GoTo };
constexpr const char *wayNames[] = {"Bring it", "Go to it", nullptr};

struct MarkedVehicle {
    GameMark mark;
    OwnedVehicle vehicle; /* with id 0 when the game does not say which one it is */
    Vehicle inWorld;      /* while it is near enough */
    int32_t way = Bring;  /* what Cross does with it */
    char label[64] = "";
};

constexpr int32_t mostOnMap = 16;

constexpr int32_t mostSearches = 3;
int32_t searchesLeft; /* for the names of the vehicles on the map */

FixedList<MarkedVehicle, mostOnMap> marked;
FixedList<OwnedVehicle, OwnedVehicle::most> parked; /* in a garage */
FixedList<OwnedVehicle, OwnedVehicle::most> kept;   /* those that this menu added */
FixedList<Item, 5 + mostOnMap + (2 * OwnedVehicle::most)> rows;

void fillRows();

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
    constexpr uint32_t idShift = 32;
    static uint64_t words[0x800];
    const auto owned = ownedVehicles();
    const ScriptMemory scripts = ScriptMemory::find();
    uint64_t before = 0;
    for (uint64_t at = 0; at + sizeof words <= scripts.size; at += sizeof words) {
        if (!memory::readBytes(scripts.start + at, words, sizeof words)) {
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
                    const uintptr_t start = scripts.start + at + (i * sizeof words[0]) - sizeof words[0];
                    giveToItsMark(vehicle, memory::read<UsedVehicle>(start).position);
                }
            }
        }
    }
}

/* None while it is far away, as it is not in the world then. */
Vehicle vehicleOf(const MarkedVehicle &marked) {
    const VehicleInfo *const info = infoOf(marked.vehicle);
    return vehicleAt(marked.mark.position, info ? &info->model : nullptr);
}

/* One that is not in the world is delivered. That needs its name, so the player fetches one without. */
void bring(const MarkedVehicle &marked) {
    const VehicleInfo *const info = infoOf(marked.vehicle);
    if (const Vehicle vehicle = vehicleOf(marked)) {
        bringVehicle(vehicle);
    } else if (info && areKnown(needs<deliveryNeeds>)) {
        orderDelivery(marked.vehicle, info->model);
    } else {
        fetchVehicle(marked.mark.position);
    }
}

/* A vehicle that was moved or delivered has another mark than before. */
bool findMarkAgain(MarkedVehicle &chosen) {
    if (const GameMark now = GameMarks().find(chosen.mark.number)) {
        chosen.mark = now;
        return true;
    }
    fillRows();
    for (const MarkedVehicle &each : marked) {
        if (chosen.vehicle.id != 0 && each.vehicle.id == chosen.vehicle.id) {
            chosen.mark = each.mark;
            return true;
        }
    }
    return false;
}

void use(const Item &row) {
    MarkedVehicle chosen = row.context<MarkedVehicle>();
    if (!findMarkAgain(chosen)) {
        showProblem("It has moved. Pick it again.");
    } else if (chosen.way == GoTo) {
        constexpr Vec3 beside = {.x = 3.0F};
        teleportToMark(chosen.mark.position + beside);
    } else {
        bring(chosen);
    }
}

void writeLabel(MarkedVehicle &marked) {
    TextWriter label(marked.label);
    marked.inWorld = vehicleOf(marked);
    if (const char *const name = nameOf(marked.vehicle)) {
        label.append(name, marked.vehicle.user == lucia ? " (Lucia)" : " (Jason)");
    } else if (marked.inWorld) {
        writeEntityName(label, marked.inWorld);
    } else {
        const char *const kind = gameText(marked.mark.name);
        label.append(kind ? kind : "Vehicle");
    }
    const float distance = Player::current().position().distance(marked.mark.position);
    label.append(", ", static_cast<int32_t>(distance), " m");
}

/* The rows are made anew now and then, which must not change what Cross does. */
void keepWays(List<const MarkedVehicle> before) {
    for (MarkedVehicle &each : marked) {
        for (const MarkedVehicle &old : before) {
            const bool isSame =
                each.vehicle.id != 0 ? each.vehicle.id == old.vehicle.id : each.mark.number == old.mark.number;
            if (isSame) {
                each.way = old.way;
            }
        }
    }
}

VehicleCard cardOf(const OwnedVehicle &vehicle) {
    const VehicleInfo *const info = infoOf(vehicle);
    return {.model = info ? info->model : VehicleModel::None};
}

/* Of a vehicle on the map, or of one in the garage. The other rows have none. */
VehicleCard cardOf(const Item &row) {
    if (row.kind() == ItemKind::Choice) {
        const auto &chosen = row.context<MarkedVehicle>();
        return chosen.inWorld ? VehicleCard::of(chosen.inWorld) : cardOf(chosen.vehicle);
    }
    return row.hasContext() ? cardOf(row.context<OwnedVehicle>()) : VehicleCard{};
}

void addThoseOnMap() {
    static FixedList<MarkedVehicle, mostOnMap> before;
    before = marked;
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
    keepWays({before.begin(), before.size()});
    for (MarkedVehicle &each : marked) {
        writeLabel(each);
        rows.add(Choice(each.label, each.way, wayNames)
                     .withoutPosition()
                     .onConfirm(use)
                     .with(&each)
                     .about("Left and right choose whether it comes to you or you go to it"));
    }
}

void callOut(const Item &row) {
    const auto &vehicle = row.context<OwnedVehicle>();
    if (const VehicleInfo *const info = infoOf(vehicle)) {
        orderDelivery(vehicle, info->model);
    }
}

void addThoseInGarage() {
    parked.clear();
    for (const OwnedVehicle &vehicle : ownedVehicles()) {
        if (vehicle.isInGarage && nameOf(vehicle)) {
            parked.add(vehicle);
        }
    }
    for (const OwnedVehicle &vehicle : parked) {
        if (infoOf(vehicle)) {
            rows.add(Action(Name{nameOf(vehicle)}, callOut)
                         .with(&vehicle)
                         .needs(needs<deliveryNeeds>)
                         .about("Cross has it delivered to you for free, like a call with your phone"));
        } else {
            rows.add(Info(Name{nameOf(vehicle)}, nullptr));
        }
    }
    if (parked.size() == 0) {
        rows.add(Info("The garage is empty", nullptr));
    }
}

void addKeptOnes() {
    kept.clear();
    for (const OwnedVehicle &vehicle : ownedVehicles()) {
        if (isKeptByMenu(vehicle) && nameOf(vehicle)) {
            kept.add(vehicle);
        }
    }
    if (kept.size() == 0) {
        return;
    }
    rows.add(Section("Remove from my garage"));
    for (const OwnedVehicle &vehicle : kept) {
        rows.add(Action(Name{nameOf(vehicle)}, giveUpVehicle)
                     .with(&vehicle)
                     .needs(needs<keepVehicleNeeds>)
                     .about("Only vehicles that you added with this menu are here"));
    }
}

void fillRows() {
    rows.clear();
    rows.add(Section("On the map"));
    addThoseOnMap();
    rows.add(Section("In the garage"));
    addThoseInGarage();
    rows.add(keepVehicleRow);
    addKeptOnes();
    ownedVehiclesPage.items = rows;
}

void open(const Page & /*page*/) {
    prepareDelivery();
    marked.clear();
    searchesLeft = mostSearches;
    fillRows();
}

bool hasNewMarks() {
    const GameMarks now;
    int32_t found = 0;
    for (const GameMark &mark : now) {
        found += mark.style == markStyles::personalVehicle && found < mostOnMap ? 1 : 0;
    }
    bool isNew = found != marked.size();
    for (const MarkedVehicle &each : marked) {
        isNew = isNew || !now.find(each.mark.number);
    }
    return isNew;
}

/* The scripts take a moment to learn where a vehicle is that was just delivered. */
bool isToSearchAgain() {
    constexpr uint32_t framesBetween = 90;
    if (searchesLeft == 0 || frameNumber() % framesBetween != 0) {
        return false;
    }
    searchesLeft--;
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const MarkedVehicle &each : marked) {
        if (each.vehicle.id == 0) {
            return true;
        }
    }
    return false;
}

int32_t countKept() {
    int32_t count = 0;
    for (const OwnedVehicle &vehicle : ownedVehicles()) {
        count += isKeptByMenu(vehicle) && nameOf(vehicle) ? 1 : 0;
    }
    return count;
}

int32_t countInGarage() {
    int32_t count = 0;
    for (const OwnedVehicle &vehicle : ownedVehicles()) {
        count += vehicle.isInGarage && nameOf(vehicle) ? 1 : 0;
    }
    return count;
}

/* While the page is on the screen, the player and the vehicles move on. */
void refresh() {
    constexpr uint32_t framesBetween = 15;
    const Item *const selected = selectedItem();
    if (selected < rows.begin() || selected >= rows.end() || frameNumber() % framesBetween != 0) {
        return;
    }
    if (countInGarage() != parked.size() || countKept() != kept.size() || hasNewMarks()) {
        searchesLeft = mostSearches;
        fillRows();
        return;
    }
    if (isToSearchAgain()) {
        fillRows();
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

} // namespace

bool canReadOwnedVehicles() {
    const OwnedList list = readList();
    return isAsExpected(list) && list.count <= OwnedVehicle::most;
}

FixedList<OwnedVehicle, OwnedVehicle::most> ownedVehicles() {
    FixedList<OwnedVehicle, OwnedVehicle::most> owned;
    const OwnedList list = readList();
    if (!isAsExpected(list)) {
        return owned;
    }
    for (uint32_t i = 0; i < list.room; i++) {
        if (memory::read<Place>(list.places + (i * sizeof(Place))).nextFree != inUse) {
            continue;
        }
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

bool mayBeOwned(const Vehicle &vehicle) {
    const VehicleInfo *const info = ol::infoOf(static_cast<VehicleModel>(vehicle.model()));
    if (!info || info->textKey == 0) {
        return false;
    }
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const OwnedVehicle &owned : ownedVehicles()) {
        if (owned.nameKey == info->textKey && !owned.isInGarage) {
            return true;
        }
    }
    return false;
}

const char *nameOf(const OwnedVehicle &vehicle) {
    const VehicleInfo *const info = infoOf(vehicle);
    return info ? nameOf(*info) : gameText(vehicle.nameKey);
}

Page ownedVehiclesPage = {
    .title = "Garage",
    .opened = open,
    .picture = [](const Item &row) { return cardOf(row).picture(); },
    .facts = [](PictureFacts &out, const Item &row) { cardOf(row).write(out); },
};

const Feature ownedVehiclesFeature = {.frame = refresh};
