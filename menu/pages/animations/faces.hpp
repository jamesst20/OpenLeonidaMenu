#pragma once

#include "ol/ol.hpp"

/*
 * What a face can do. There are two kinds:
 * - One that stays has the number of a face in its id. The game has them for everybody, and plays them by itself.
 * - One that ends by itself has a clip in its id, as in the lists of clips.
 */
extern const ol::List<const ol::CatalogGroup> faceGroups;
