#pragma once

#include "ol/ol.hpp"

/* The text on the license plate of the player's vehicle. */
namespace plate {

/* Texts to choose from, up to eight letters and digits. */
extern int32_t choice;
extern const char *const texts[];

void useChoice();

/* Asks for a text with the keyboard, and keeps it in the settings. */
void typeOwn();

/* A new one, as the game makes them. */
void useRandom();

/* Up to eight letters, digits and spaces, in the middle of the plate. Returns false for a vehicle without one. */
bool write(const ol::Vehicle &vehicle, const char *text);

} // namespace plate

extern const ol::Feature plateFeature;

inline constexpr auto plateNeeds = ol::listOf<menu::addresses::vehicleDrawing, ol::addresses::entityObject>;
