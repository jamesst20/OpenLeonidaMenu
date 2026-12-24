#pragma once

#include "ol/ol.hpp"

/* The part of the Extras page that moves the vehicle around. */
namespace stunts {

extern bool instantStop;
extern bool spin;

extern int32_t trick;
extern const char *const trickNames[];
void runTrick();
void doTrick(const ol::Vehicle &vehicle, int32_t number);

extern int32_t speedLimit;
extern const char *const speedLimitNames[];

extern int32_t balance;
extern const char *const balanceNames[];

/* Call every frame. */
void update();

} // namespace stunts

inline constexpr auto stuntNeeds =
    ol::listOf<ol::Entity::velocityNeeds, ol::natives::entitySpin, ol::addresses::entityObject>;
