#pragma once

#include "ol/ol.hpp"

/* Camera: the field of view, first person, other views on the player and shaking. */
extern const ol::Page cameraMenuPage;
extern const ol::Feature shakeFeature;

/* Other views on the player: free, from above, around them and from the front. */
extern const ol::Page cameraPage;
extern const ol::Feature cameraFeature;

/* Field of view, first person and the camera behind vehicles */
extern const ol::Page playerCameraPage;
extern const ol::Feature playerCameraFeature;

/* Without the slow-motion view of a crash. */
extern bool noCrashCamera;
extern const ol::Feature crashCameraFeature;

inline constexpr const ol::OffsetId *crashCameraNeeds = ol::needs<menu::addresses::cameraData>;

/* The game's own camera again, without anything of these pages that is not a switch in the settings. */
void resetCamera();
void stopViews();
void resetPlayerCamera();
