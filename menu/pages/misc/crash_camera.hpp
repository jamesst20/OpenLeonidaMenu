#pragma once

#include "ol/ol.hpp"

/* Without the slow-motion view of a crash. */
extern bool noCrashCamera;
extern const ol::Feature crashCameraFeature;

inline constexpr const ol::OffsetId *crashCameraNeeds = ol::needs<menu::addresses::cameraData>;
