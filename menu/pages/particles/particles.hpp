#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

extern const Rows particleRows;
extern const ol::Feature particlesFeature;
extern const Rows moreParticleRows;

inline constexpr auto cashBurst = ol::Particle::named("exp_grd_breach_cash", "exp_core");
inline constexpr auto bloodMist = ol::Particle::named("blood_mist_prop", "core_blood");

/* Fire on the player's head and hands, and on the wheels. */
extern bool ghostRider;
