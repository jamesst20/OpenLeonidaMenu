#pragma once

#include "ol/ol.hpp"

/* What the makers of the game called the model of something in the world, such as "Barrier plastic 01c". It comes from
 * the model itself, so it is in English only. Returns false, and writes nothing, when the model is not loaded. */
bool writeModelName(ol::TextWriter &out, const ol::Entity &entity);

inline constexpr auto modelNameNeeds = ol::listOf<menu::addresses::drawables, menu::addresses::fragments>;
