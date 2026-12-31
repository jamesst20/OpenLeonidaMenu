#pragma once

#include "ol/ol.hpp"

/* Without the views that the game shows when nobody touches the controller. */
extern bool noIdleCamera;
extern const ol::Feature idleCameraFeature;

inline constexpr const ol::OffsetId *idleCameraNeeds = ol::needs<menu::addresses::idleCameraAllowed>;

/* For one frame. */
void holdIdleCamera();
