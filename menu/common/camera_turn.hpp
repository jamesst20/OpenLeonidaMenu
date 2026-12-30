#pragma once

#include "ol/ol.hpp"

/* Up is positive, in radians. */
float pitchOf(const ol::Vec3 &direction);

/* From minus half a turn to half a turn, the shorter way. */
float withinHalfTurn(float angle);

/* Turns the camera behind the player this way. In a frame with this the game does not turn it with the stick. */
void turnCameraTo(float heading, float pitch);
