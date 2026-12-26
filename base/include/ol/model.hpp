#pragma once

#include "ol/native.hpp"

namespace ol {

/* A model must be loaded before the game can make something from it, which takes some frames: request it, wait
 * until it is loaded, make the thing, and release the model. */
void requestModel(uint64_t model);
bool isModelLoaded(uint64_t model);
void releaseModel(uint64_t model);

inline constexpr auto modelNeeds = listOf<natives::modelRequest, natives::modelLoaded, natives::modelRelease>;

} // namespace ol
