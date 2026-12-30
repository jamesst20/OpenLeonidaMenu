#pragma once

#include "ol/ol.hpp"

/* One list for each kind, such as the shops, with a group for each kind of shop */
extern const ol::List<const ol::List<const ol::CatalogGroup>> placeGroups;
extern const ol::List<const ol::CatalogGroup> cardGroups;
extern const ol::List<const ol::CatalogGroup> collectibleGroups;
extern const ol::List<const ol::CatalogGroup> sightGroups;

/* What the game calls it, or nullptr when it has no name for it. */
const char *secretNameOf(const ol::CatalogEntry &entry);

/* The id of a place is its position: x, y and z in decimetres, 21 bits each. */
namespace placeId {

inline constexpr uint32_t bits = 21;
inline constexpr uint64_t mask = 0x1fffff;
inline constexpr int64_t zero = 0x100000; /* so that none is negative */

constexpr uint64_t pack(float metres) {
    return static_cast<uint64_t>(static_cast<int64_t>(metres * 10.0F) + zero);
}

constexpr float unpack(uint64_t id, uint32_t part) {
    return static_cast<float>(static_cast<int64_t>((id >> (part * bits)) & mask) - zero) / 10.0F;
}

} // namespace placeId

constexpr ol::CatalogEntry place(const char *name, float x, float y, float z) {
    using namespace placeId;
    return {.name = name, .id = pack(x) | (pack(y) << bits) | (pack(z) << (2U * bits))};
}

/* On the ground there, however high that is. */
inline constexpr float unknownHeight = -9000.0F;

constexpr ol::CatalogEntry ground(const char *name, float x, float y) {
    return place(name, x, y, unknownHeight);
}

constexpr ol::Vec3 positionOf(const ol::CatalogEntry &entry) {
    return {
        .x = placeId::unpack(entry.id, 0),
        .y = placeId::unpack(entry.id, 1),
        .z = placeId::unpack(entry.id, 2),
    };
}

extern const ol::Page locationsPage; /* with those used last */
extern const ol::Feature locationsFeature;
extern ol::Page collectiblesPage; /* with the cards */
extern ol::Page sightsPage;
