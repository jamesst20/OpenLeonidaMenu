#include "common/slow_motion.hpp"

using namespace ol;

namespace {

constexpr float scales[] = {1.0F, 0.75F, 0.5F, 0.25F};
constexpr int32_t half = 2;

bool wantedNow;
int32_t applied;

} // namespace

namespace slowMotion {

int32_t choice;
const char *const names[] = {"Off", "x0.75", "x0.5", "x0.25", nullptr};

void useNow() {
    wantedNow = true;
}

/* The game sets the normal speed again by itself, for example after a cutscene. */
void update() {
    constexpr uint32_t applyFrames = 30;
    const int32_t wanted = choice == 0 && wantedNow ? half : choice;
    wantedNow = false;
    if (wanted == applied && (wanted == 0 || frameNumber() % applyFrames != 0)) {
        return;
    }
    menu::natives::timeScale.call(scales[wanted]);
    applied = wanted;
}

} // namespace slowMotion
