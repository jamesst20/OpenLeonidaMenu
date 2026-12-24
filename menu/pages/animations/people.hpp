#pragma once

#include "ol/ol.hpp"

/* On whom the animations are played, which the player chooses in the menu. */
namespace animated {

namespace target {

constexpr int32_t me = 0;
constexpr int32_t nearest = 1;
constexpr int32_t everybody = 2;
constexpr int32_t guards = 3;
constexpr const char *names[] = {"Me", "Nearest ped", "All nearby peds on foot", "My bodyguards", nullptr};

} // namespace target

constexpr ol::IntRange radiusRange = {.min = 5, .max = 100, .step = 5, .initial = 20};

extern int32_t playOn;
extern int32_t radius; /* metres, for all nearby */

/* Stops whoever plays one, and chooses anew. Empty when nobody is on foot. */
ol::List<const ol::Person> choosePeople();

/* The player, and then whoever is nearest. Empty unless both are on foot. */
ol::List<const ol::Person> choosePair();

/* The first of those who were chosen, or empty. */
ol::Person firstOfPeople();

void stopPeople();
void forgetPeople();

} // namespace animated
