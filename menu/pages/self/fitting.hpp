#pragma once

#include "who/who.hpp"

#include "ol/ol.hpp"

/* The clothes of whoever the page is about: the player, or everybody who is chosen. What it tells is about the first of
 * them. */
namespace fitting {

ol::MadeFor madeFor();
ol::List<ol::ClothesPiece> pieces(ol::List<ol::ClothesPiece> room);

/* What is in a slot, or will be soon. */
ol::ClothesPiece pieceIn(ol::ClothesSlot slot);

void putOn(const ol::ClothesPiece &piece);

/* Others keep their garments: see OthersDresser. */
void takeOff(const ol::ClothesPiece &piece);

void undo();

} // namespace fitting
