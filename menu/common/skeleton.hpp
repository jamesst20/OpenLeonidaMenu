#pragma once

#include "common/screen_box.hpp"

/* What is inside of people. Animals have other bones, so nothing is drawn for most of them. */

/* Where it is in the world. Returns false when they do not have the bone. */
bool findBone(const ol::Entity &entity, uint32_t name, ol::Vec3 &place);

/* Lines along the bones, for one frame. */
void drawSkeleton(const ol::Entity &person, uint32_t color, float line);

/* A circle around the head, for one frame. */
void drawHead(const ol::Entity &person, uint32_t color, float line);

inline constexpr auto skeletonNeeds =
    ol::listOf<screenBoxNeeds, ol::natives::entityBone, menu::natives::entityBonePosition>;
