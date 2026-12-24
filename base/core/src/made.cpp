#include "ol/made.hpp"

#include "core/spawn.hpp"

namespace ol {

namespace {

constexpr int32_t most = 256;

Entity made[most];
int32_t madeCount;

} // namespace

void rememberMade(const Entity &entity) {
    if (!entity) {
        return;
    }
    if (madeEntities().size() == most) {
        madeCount--;
        for (int32_t i = 0; i < madeCount; i++) {
            made[i] = made[i + 1];
        }
    }
    made[madeCount++] = entity;
}

void forgetMade() {
    madeCount = 0;
}

List<const Entity> madeEntities() {
    int32_t left = 0;
    for (int32_t i = 0; i < madeCount; i++) {
        if (made[i]) {
            made[left++] = made[i];
        }
    }
    madeCount = left;
    return {made, madeCount};
}

} // namespace ol
