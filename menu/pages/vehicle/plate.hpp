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

/* Up to eight letters, digits and spaces. Empty when there is no plate, or none that is drawn yet. */
struct Text {
    char letters[9] = {};

    [[nodiscard]] bool isEmpty() const { return letters[0] == '\0'; }
    friend bool operator==(const Text &a, const Text &b) { return ol::sameText(a.letters, b.letters); }
};

/* What the plate of a vehicle shows, also when the game chose it. */
Text textOf(const ol::Vehicle &vehicle);

/* Puts it in the middle of the plate, where it stays until the vehicle is gone. An empty text changes nothing. Returns
 * false for a vehicle without a plate. */
bool write(const ol::Vehicle &vehicle, const char *text);

/* The same for a new vehicle that just got its parts, as soon as its plate is there. */
void writeWhenReady(const ol::Vehicle &vehicle, const Text &text);

} // namespace plate

extern const ol::Feature plateFeature;

inline constexpr auto plateNeeds = ol::listOf<menu::addresses::vehicleDrawing, menu::natives::vehicleRandomPlate,
                                              ol::addresses::vehicleLook, ol::addresses::entityObject>;
