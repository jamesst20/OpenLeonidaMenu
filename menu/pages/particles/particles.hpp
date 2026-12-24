#pragma once

#include "ol/ol.hpp"

extern const ol::Page particlesPage;
extern const ol::Feature particlesFeature;

inline constexpr auto cashBurst = ol::Particle::named("exp_grd_breach_cash", "exp_core");
inline constexpr auto bloodMist = ol::Particle::named("blood_mist_prop", "core_blood");

/* Fire on the player's head and hands, and on the wheels. */
extern bool ghostRider;
