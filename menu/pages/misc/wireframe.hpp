#pragma once

#include "ol/ol.hpp"

/* Draws the world as lines. */
extern bool wireframe;
extern const ol::Feature wireframeFeature;

inline constexpr const ol::OffsetId *wireframeNeeds =
    ol::needs<menu::addresses::rasterStates, menu::addresses::worldRasterState>;
