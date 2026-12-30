#pragma once

#include "ol/ol.hpp"

/* The part of the Extras page that moves the vehicle around. */
namespace stunts {

extern bool instantStop;
extern bool spin;

/* While the player holds the buttons of the instant stop. */
bool isStopping();

extern int32_t trick;
extern const char *const trickNames[];
void runTrick();
void doTrick(const ol::Vehicle &vehicle, int32_t number);

extern int32_t speedLimit; /* km/h, or 0 */
inline constexpr ol::IntRange speedLimits = {.min = 0, .max = 300, .step = 10, .initial = 0};

extern int32_t balance;
extern const char *const balanceNames[];

/* Call every frame. */
void update();

} // namespace stunts

inline constexpr auto stuntNeeds =
    ol::listOf<ol::Entity::velocityNeeds, ol::natives::entitySpin, ol::addresses::entityObject>;
