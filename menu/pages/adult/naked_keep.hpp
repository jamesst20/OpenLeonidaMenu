#pragma once

#include "ol/ol.hpp"

/* Persists clothes taken off by Naked across reloads, keeps story scripts from putting the same outfit right back on,
 * and refills a character's saved outfit slot if a script clears it while naked. */
namespace nakedKeep {

constexpr int32_t mostSavedGarments = 48;
constexpr int32_t wordsPerCharacter = mostSavedGarments * 2;

extern uint32_t savedLuciaClothes[wordsPerCharacter];
extern uint32_t savedJasonClothes[wordsPerCharacter];
extern uint32_t savedUndressed[2];

void markStripped(const ol::Person &person, ol::List<const ol::ClothesPiece> garments);
void markDressed(int32_t character);
ol::List<ol::ClothesPiece> savedGarmentsFor(int32_t character, ol::List<ol::ClothesPiece> room);
void update();
void reset();

} // namespace nakedKeep
