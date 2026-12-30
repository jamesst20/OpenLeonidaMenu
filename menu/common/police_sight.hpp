#pragma once

#include "ol/ol.hpp"

inline constexpr auto policeSightNeeds = ol::listOf<ol::natives::wantedLevel, menu::natives::policeCaseState>;

/* Whether an officer sees the player now, which makes the stars white and the map red. The police may still be on their
 * way when it is false: policeHiddenTime only counts once they have seen the player. Without stars nobody sees the
 * player, also while the police still search. */
inline bool isSeenByPolice(const ol::Player &player) {
    constexpr uint32_t seen = 1;
    return player.wantedLevel() > 0 && menu::natives::policeCaseState.call<uint32_t>(player, 0, 1) == seen;
}
