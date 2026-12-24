#pragma once

#include "ol/entity.hpp"
#include "ol/model.hpp"

/* Objects that the menu puts in the world. */

namespace ol {

struct PropRequest {
    uint64_t model = 0;
    Vec3 position;
    Vec3 forward;
    bool lying = false; /* on its back, with the top forward */
};

/* Gets an empty entity when it did not work. */
using PropReady = void (*)(const Entity &prop);

/* Loads the model and makes the object, which takes some frames. Returns false while it still works
 * on another one. */
bool requestProp(const PropRequest &request, PropReady ready);

/* The corners of a model, from its own middle. */
struct Bounds {
    Vec3 min;
    Vec3 max;

    /* False when the model has no size. */
    explicit operator bool() const { return max.x > min.x && max.y > min.y && max.z > min.z; }
};

Bounds propBounds(const Entity &prop);

inline constexpr auto propNeeds =
    listOf<modelNeeds, addresses::objectCreate, addresses::objectQueue, addresses::objectNumber>;

} // namespace ol
