#pragma once

#include "common/fight.hpp"

/* The part of the Chaos page about zombies. */
namespace zombies {

extern bool isOn;

extern int32_t most; /* at once */
inline constexpr ol::IntRange mostRange = {.min = 1, .max = 48, .step = 1, .initial = 12};

extern int32_t spawnSpeed;
extern const char *const spawnSpeedNames[];

extern int32_t difficulty;
extern const char *const difficultyNames[];

} // namespace zombies

extern const ol::Feature zombiesFeature;

inline constexpr auto zombieNeeds =
    ol::listOf<ol::personNeeds, fightNeeds, ol::rayNeeds, menu::natives::pedWalkStyle, ol::natives::entityHealth>;
