#include "misc/station_tiles.hpp"

using namespace ol;

uintptr_t StationTiles::place() {
    constexpr uintptr_t listAt = 0x8;
    const uintptr_t radio = memory::readPointer(menu::addresses::radioStations.get());
    return radio != 0 ? radio + listAt : 0;
}

bool StationTiles::isInPlace() const {
    return place() != 0 && memory::readPointer(place()) == reinterpret_cast<uintptr_t>(&tiles_);
}

/* The game may read the list at any time, so it never counts more than there is. */
bool StationTiles::add(List<const StationTile> tiles) {
    const uintptr_t list = place();
    if (list == 0) {
        return false;
    }
    if (!isInPlace()) {
        const auto now = memory::read<GameList>(list);
        const size_t size = now.count * sizeof(StationTile);
        if (now.count == 0 || now.count > mostInGame || !memory::readBytes(now.tiles, &tiles_, size)) {
            return false;
        }
        before_ = now;
    }
    const auto added = clamp<int32_t>(tiles.size(), 0, mostAdded);
    for (int32_t i = 0; i < added; i++) {
        tiles_[before_.count + i] = tiles[i];
    }
    const auto count = static_cast<uint16_t>(before_.count + added);
    return memory::write<uintptr_t>(list + offsetof(GameList, tiles), reinterpret_cast<uintptr_t>(&tiles_)) &&
           memory::write<uint16_t>(list + offsetof(GameList, room), count) &&
           memory::write<uint16_t>(list + offsetof(GameList, count), count);
}

void StationTiles::takeBack() {
    if (!isInPlace()) {
        return;
    }
    const uintptr_t list = place();
    memory::write<uint16_t>(list + offsetof(GameList, count), before_.count);
    memory::write<uint16_t>(list + offsetof(GameList, room), before_.room);
    memory::write<uintptr_t>(list + offsetof(GameList, tiles), before_.tiles);
}
