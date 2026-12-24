#pragma once

/* Angles are in radians. */

namespace ol {

inline constexpr float pi = 3.14159265F;
inline constexpr float fullTurn = 2.0F * pi;
inline constexpr float degree = pi / 180.0F;

/* The game's heading for a direction: 0 is north, and it grows to the west. */
float headingOf(float x, float y);

float sin(float angle);
float cos(float angle);

/* The same angle between 0 and a full turn. */
float withinTurn(float angle);

} // namespace ol
