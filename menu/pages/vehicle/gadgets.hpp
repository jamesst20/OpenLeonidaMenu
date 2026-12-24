#pragma once

#include "ol/ol.hpp"

/* The part of the Extras page that adds something to the vehicle. */
namespace gadgets {

extern int32_t weapon;
extern const char *const weaponNames[];

extern bool hydraulics;

extern bool autoDrive;
void changeAutoDrive();

void burstTyres();
void destroyBody();

/* Call every frame. */
void update();

} // namespace gadgets
