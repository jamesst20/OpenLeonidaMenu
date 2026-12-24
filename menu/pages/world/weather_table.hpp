#pragma once

#include "ol/ol.hpp"

/* What the game keeps for each weather. It is changed for all of them, so it stays when the weather changes. */
namespace weatherTable {

/* The game's names. The first leaves it to the weather. */
struct Wish {
    uint32_t clouds = 0;
    uint32_t wind = 0;

    bool operator==(const Wish &) const = default;
};

/* For every frame. */
void keep(const Wish &wish);

/* Forgets what was changed, for when the menu starts. */
void reset();

inline constexpr auto offsets = ol::listOf<menu::addresses::weathers, menu::addresses::weatherCount,
                                           menu::addresses::cloudSets, menu::addresses::cloudSetCount>;

} // namespace weatherTable
