#pragma once

#include "ol/ol.hpp"

/* The minimap as a circle or with square corners. */

enum class MinimapShape : int32_t { Normal, Circle, Square };

inline int32_t minimapShape;
inline constexpr const char *minimapShapeNames[] = {"Normal", "Circle", "Square corners", nullptr};

inline constexpr ol::Item minimapShapeItem =
    ol::Choice("Minimap shape", minimapShape, minimapShapeNames)
        .needs(ol::needs<ol::addresses::gfxRelease, menu::addresses::mapPartClass, menu::addresses::mapDrawingClass,
                         menu::values::hudPartParent, menu::values::hudPartBox, menu::values::hudPartChildren,
                         menu::values::mapPartDrawing, menu::values::mapPartInner, menu::values::mapPartIcons,
                         menu::values::mapCorners, menu::values::mapPlayer, menu::values::mapOutline,
                         menu::values::mapEdges, menu::addresses::mapSettings, menu::values::mapTilt,
                         menu::values::mapScale, menu::values::mapPartCloseness, menu::values::mapPartView>)
        .about("How the small map in the corner looks");

/* How close the minimap is. The circle takes over from the game's own way to set it. */
inline int32_t minimapZoom;
inline constexpr const char *minimapZoomNames[] = {"Normal", "Far", "Farther", nullptr};
inline constexpr float minimapScales[] = {1.0F, 0.6F, 0.3F};

inline bool isMinimapRound() {
    return static_cast<MinimapShape>(minimapShape) == MinimapShape::Circle && minimapShapeItem.isAvailable();
}

extern const ol::Feature minimapShapeFeature;
