#pragma once

#include "common/screen_box.hpp"

/* The box around a person, a vehicle or an object. Returns false when a part of it is outside the picture. */
bool findBox(const ol::Entity &entity, ScreenBox &box);

/* Whether a place is in an entity or at most that far from it, by the size of its model. */
struct Margin {
    float aside = 0.0F; /* metres */
    float above = 0.0F;
};
bool isWithin(const ol::Entity &entity, const Margin &margin, const ol::Vec3 &place);

/* How far the top of the head is above the middle of a person who stands, in metres. */
inline constexpr float topOfHead = 0.9F;

/* The direction of its top. */
ol::Vec3 upOf(const ol::Entity &entity);
