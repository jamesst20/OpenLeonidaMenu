#include "world/weather_table.hpp"

using namespace ol;

namespace weatherTable {

namespace {

struct Weather {
    uint32_t name;
    uint8_t unknown[0x10];
    uint32_t wind;
    uint8_t unknown2[0x10];
    uintptr_t clouds;
    uint8_t unknown3[8];
};
static_assert(sizeof(Weather) == 0x38, "the size in the game");

struct Usual {
    uintptr_t clouds;
    uint32_t wind;
};

constexpr int32_t mostWeathers = 256;

Usual usual[mostWeathers];
int32_t usualCount;
uintptr_t knownTable; /* the one that `usual` is from */
Wish applied;

/* The place of a cloud set, or 0. */
uintptr_t findClouds(uint32_t name) {
    constexpr size_t setSize = 0x170;
    constexpr uint32_t mostSets = 64;
    const uintptr_t sets = memory::readPointer(menu::addresses::cloudSets.get());
    const auto setCount = memory::read<uint32_t>(menu::addresses::cloudSetCount.get());
    for (uint32_t i = 0; sets != 0 && i < setCount && i < mostSets; i++) {
        if (const uintptr_t set = sets + (setSize * i); memory::read<uint32_t>(set) == name) {
            return set;
        }
    }
    return 0;
}

bool learn(uintptr_t table) {
    const auto weathers = memory::read<int32_t>(menu::addresses::weatherCount.get());
    if (weathers <= 0 || weathers > mostWeathers || !memory::isReadable(table, sizeof(Weather) * weathers)) {
        return false;
    }
    for (int32_t i = 0; i < weathers; i++) {
        const auto weather = memory::read<Weather>(table + (sizeof(Weather) * i));
        usual[i] = {.clouds = weather.clouds, .wind = weather.wind};
    }
    usualCount = weathers;
    knownTable = table;
    return true;
}

void apply(uintptr_t table, const Wish &wish) {
    const uintptr_t clouds = wish.clouds != 0 ? findClouds(wish.clouds) : 0;
    for (int32_t i = 0; i < usualCount; i++) {
        const uintptr_t place = table + (sizeof(Weather) * i);
        const auto weather = memory::read<Weather>(place);
        const uintptr_t wantedClouds = clouds != 0 ? clouds : usual[i].clouds;
        const uint32_t wantedWind = wish.wind != 0 ? wish.wind : usual[i].wind;
        if (weather.clouds != wantedClouds) {
            memory::write<uintptr_t>(place + offsetof(Weather, clouds), wantedClouds);
        }
        if (weather.wind != wantedWind) {
            memory::write<uint32_t>(place + offsetof(Weather, wind), wantedWind);
        }
    }
}

} // namespace

/* The game may load the table again, so it is looked at now and then. */
void keep(const Wish &wish) {
    constexpr uint32_t applyFrames = 30;
    const bool isWished = wish != Wish{};
    const bool isTime = isWished && frameNumber() % applyFrames == 0;
    if ((wish == applied && !isTime) || !areKnown(needs<offsets>)) {
        return;
    }
    const uintptr_t table = memory::readPointer(menu::addresses::weathers.get());
    if (table == 0 || (table != knownTable && !learn(table))) {
        return;
    }
    apply(table, wish);
    applied = wish;
}

void reset() {
    knownTable = 0;
    applied = {};
}

} // namespace weatherTable
