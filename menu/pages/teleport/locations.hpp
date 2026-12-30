#pragma once

#include "ol/ol.hpp"

/* One list for each kind, such as the shops, with a group for each kind of shop */
extern const ol::List<const ol::List<const ol::CatalogGroup>> placeGroups;
extern const ol::List<const ol::CatalogGroup> cardGroups;
extern const ol::List<const ol::CatalogGroup> collectibleGroups;
extern const ol::List<const ol::CatalogGroup> sightGroups;

/* What the game calls it, or nullptr when it has no name for it. */
const char *secretNameOf(const ol::CatalogEntry &entry);

/* Where the game remembers which things the player has. */
enum class FoundIn : uint8_t { Cards, Jumps, Weapons };

/* A list of things, with what the game calls each of them. */
struct FoundList {
    template <size_t size>
    constexpr FoundList(FoundIn place, const ol::CatalogEntry (&places)[size], const uint32_t (&ids)[size])
        : place(place), places(places), ids(ids) {}

    FoundIn place;
    ol::List<const ol::CatalogEntry> places;
    ol::List<const uint32_t> ids;
};

/* One where the game only tells how many the player has. */
struct CountedList {
    ol::List<const ol::CatalogEntry> places;
    uint32_t kind = 0;
};

inline constexpr int32_t mostFound = 720; /* in all the lists */
inline constexpr int32_t mostCounted = 4;
extern const ol::List<const FoundList> foundLists;
extern const ol::List<const CountedList> countedLists;

/* What the list of the safes calls the building of a safe, or nullptr when it is in none of them. */
const char *nameOfSafeAt(const ol::Vec3 &place);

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
extern ol::Page progressPage; /* how much of all that the player has */
