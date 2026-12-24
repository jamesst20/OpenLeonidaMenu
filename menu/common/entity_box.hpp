#pragma once

#include "common/screen_box.hpp"

/* The box around a person, a vehicle or an object. Returns false when a part of it is outside the picture. */
bool findBox(const ol::Entity &entity, ScreenBox &box);

/* The same, or a small box in its middle when it is too near to see all of it. */
bool findOnScreen(const ol::Entity &entity, ScreenBox &box);

/* The direction of its top. */
ol::Vec3 upOf(const ol::Entity &entity);
