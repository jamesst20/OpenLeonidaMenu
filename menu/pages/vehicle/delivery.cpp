#include "vehicle/delivery.hpp"

#include "common/script_memory.hpp"

using namespace ol;

namespace {

/* The script that delivers vehicles counts the free ones of the day, and so does what it saves of itself. */
constexpr uint64_t serviceClass = 0x2051f5e3c2e1b958;
constexpr uintptr_t serviceSaved = 0x28;
constexpr uintptr_t serviceCount = 0x110;

constexpr uint64_t savedClass = 0x56363ce79c66fa4c;
constexpr uintptr_t savedCount = 0x10;
constexpr uintptr_t savedService = 0x18;

bool endless;
uintptr_t service; /* 0 until it is found */
uint64_t searched; /* how much of the memory */

bool isService(uintptr_t address) {
    const uintptr_t saved = memory::readPointer(address + serviceSaved);
    return saved != 0 && memory::readPointer(saved + savedService) == address &&
           scriptClassOf(address) == serviceClass && scriptClassOf(saved) == savedClass;
}

/* A part of the memory in each frame, as all of it at once would be felt. */
void searchOn() {
    constexpr uint64_t wordsAtOnce = 0x4000;
    static uintptr_t words[wordsAtOnce];
    const ScriptMemory scripts = ScriptMemory::find();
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
        const bool isInside = words[i] >= scripts.start && words[i] < scripts.start + scripts.size;
        const uintptr_t owner = start + (i * sizeof words[0]) - serviceSaved;
        if (isInside && owner >= scripts.start && isService(owner)) {
            service = owner;
            return;
        }
    }
}

void refill() {
    if (!endless) {
        return;
    }
    if (service == 0 || !isService(service)) {
        service = 0;
        searchOn();
        return;
    }
    if (memory::read<uint32_t>(service + serviceCount) != 0) {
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
const Feature deliveryFeature = {.settings = settings, .frame = refill};
