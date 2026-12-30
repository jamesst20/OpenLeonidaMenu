#pragma once

#include "common/screen_box.hpp"

/* What is inside of people. Animals have other bones, so nothing is drawn for most of them. */

/* Where it is in the world. Returns false when they do not have the bone. */
bool findBone(const ol::Entity &entity, uint32_t name, ol::Vec3 &place);

/* Lines along the bones, for one frame. */
void drawSkeleton(const ol::Entity &person, uint32_t color, float line);

/* A head on the screen. */
struct HeadView {
    ScreenCircle circle;
    float metre = 0.0F;  /* how long one is there, as a part of the height of the screen */
    float height = 0.0F; /* of its top in the world */
    bool hasBone = false;

    [[nodiscard]] float top() const { return circle.middle.y - circle.radius; }
    /* How high in the world a place on the screen above the head is. */
    [[nodiscard]] float heightAt(float y) const;
};

/* Whoever has no bone for it, as most animals, has the head where it is when a person stands. Returns false when it is
 * not on the screen. */
bool findHead(const ol::Entity &person, HeadView &head);

inline constexpr auto skeletonNeeds =
    ol::listOf<screenBoxNeeds, ol::natives::entityBone, menu::natives::entityBonePosition>;
