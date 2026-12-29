#pragma once

#include "ol/ol.hpp"

/* Engine sound: the player's vehicle with the engine of another one. The game forgets it with the vehicle. */
extern ol::Page engineSoundPage;

/* Whose engine the player's vehicle sounds like. */
void writeEngineSound(ol::TextWriter &out);
