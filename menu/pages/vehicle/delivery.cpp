#include "vehicle/delivery.hpp"

#include "common/script_memory.hpp"

using namespace ol;

namespace {

/* The script that delivers vehicles counts the free ones of the day, and so does what it saves of itself. */
constexpr uint64_t serviceClass = 0x2051f5e3c2e1b958;
constexpr uintptr_t serviceSaved = 0x28;
constexpr uintptr_t serviceState = 0x68;
constexpr uintptr_t serviceCount = 0x110;
constexpr uint64_t serviceSize = serviceCount + sizeof(uint32_t);
constexpr uint32_t isDelivering = 0x2; /* in the state */

constexpr uint64_t savedClass = 0x56363ce79c66fa4c;
constexpr uintptr_t savedCount = 0x10;
constexpr uintptr_t savedService = 0x18;
constexpr uint64_t savedSize = savedService + sizeof(uintptr_t);

bool endless;
bool isPrepared;   /* somebody may order a vehicle */
uintptr_t service; /* 0 until it is found */
uint64_t searched; /* how much of the memory */

/* What the phone tells the script. */
struct DeliveryOrder {
    uint32_t vehicle;
    uint32_t user;
    VehicleModel model;
    uint8_t options[8];
    uint32_t price; /* 0 for a free one */
    uint32_t unknown;
};

static_assert(sizeof(DeliveryOrder) == 0x20, "the order must match the game");

bool isService(const ScriptMemory &scripts, uintptr_t address) {
    if (!scripts.canHave(address, serviceSize)) {
        return false;
    }
    const uintptr_t saved = memory::readPointer(address + serviceSaved);
    return scripts.canHave(saved, savedSize) && memory::readPointer(saved + savedService) == address &&
           scriptClassOf(address) == serviceClass && scriptClassOf(saved) == savedClass;
}

/* A part of the memory in each frame, as all of it at once would be felt. */
void searchOn(const ScriptMemory &scripts) {
    constexpr uint64_t wordsAtOnce = 0x4000;
    static uintptr_t words[wordsAtOnce];
    if (searched + sizeof words > scripts.size) {
        searched = 0;
        return;
    }
    const uintptr_t start = scripts.start + searched;
    searched += sizeof words;
    if (!memory::readBytes(start, words, sizeof words)) {
        return;
    }
    for (uint64_t i = 0; i < wordsAtOnce; i++) {
        const uintptr_t owner = start + (i * sizeof words[0]) - serviceSaved;
        if (scripts.canHave(words[i], savedSize) && isService(scripts, owner)) {
            service = owner;
            return;
        }
    }
}

void frame() {
    if (!endless && !isPrepared) {
        return;
    }
    const ScriptMemory scripts = ScriptMemory::find();
    if (!isService(scripts, service)) {
        service = 0;
        searchOn(scripts);
        return;
    }
    if (endless && memory::read<uint32_t>(service + serviceCount) != 0) {
        memory::write<uint32_t>(service + serviceCount, 0);
        memory::write<uint32_t>(memory::readPointer(service + serviceSaved) + savedCount, 0);
    }
}

constexpr Item items[] = {
    Toggle("Infinite Scooter Bros credits", endless)
        .needs(needs<menu::addresses::scriptMemory>)
        .about("Free deliveries with your phone never run out"),
};

const Setting settings[] = {
    {"vehicle_free_deliveries", endless, false},
};

} // namespace

const List<const Item> deliveryRows = items;

void prepareDelivery() {
    isPrepared = true;
}

void orderDelivery(const OwnedVehicle &vehicle, VehicleModel model) {
    constexpr uint32_t orderEvent = 0x8ae82c70;
    if (service != 0 && (memory::read<uint32_t>(service + serviceState) & isDelivering) != 0) {
        showProblem("Another vehicle is on its way. Wait a moment.");
        return;
    }
    const DeliveryOrder order = {
        .vehicle = vehicle.id,
        .user = vehicle.user,
        .model = model,
        .options = {},
        .price = 0,
        .unknown = 0,
    };
    auto *const tell = menu::addresses::scriptEvent.function<void(uint32_t event, const void *data, uint32_t size)>();
    tell(orderEvent, &order, sizeof order);
}
const Feature deliveryFeature = {.settings = settings, .frame = frame};
