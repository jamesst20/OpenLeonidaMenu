#pragma once

#include "ol/ol.hpp"

/* What a shot does to what it hits, besides the harm. */
enum class ShotMode : uint8_t {
    Off,
    Delete,
    Force,
    Revive,
    Repair,
    Grapple,
    Paint,
    Doors,
    Duplicate,
    Objects,
    Magnet,
};

extern const char *const shotModeNames[];

/* Call it for a shot that hit something. */
void useShotMode(ShotMode mode, const ol::RayEnd &end);

/* What the magnet pulls. */
extern int32_t magnetTarget;
extern const char *const magnetTargetNames[];

/* Pulls what is near to a place. Call it every frame while the player aims there. */
void useMagnet(const ol::Vec3 &place);

/* Pulls the player to where the grapple hit. Call every frame. */
void updateGrapple();
