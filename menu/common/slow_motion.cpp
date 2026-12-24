#include "common/slow_motion.hpp"

using namespace ol;

namespace {

constexpr float scales[] = {1.0F, 0.75F, 0.5F, 0.25F};
constexpr float normal = 1.0F;

float wantedNow = normal;
float applied = normal;

} // namespace

namespace slowMotion {

int32_t choice;
const char *const names[] = {"Off", "x0.75", "x0.5", "x0.25", nullptr};

void useNow(float scale) {
    wantedNow = scale < wantedNow ? scale : wantedNow;
}

/* The game sets the normal speed again by itself, for example after a cutscene. */
void update() {
    constexpr uint32_t applyFrames = 30;
    useNow(scales[choice]);
    const float wanted = wantedNow;
    wantedNow = normal;
    if (wanted == applied && (wanted == normal || frameNumber() % applyFrames != 0)) {
        return;
    }
    menu::natives::timeScale.call(wanted);
    applied = wanted;
}

} // namespace slowMotion
