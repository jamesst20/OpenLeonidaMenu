#include "misc/idle_camera.hpp"

using namespace ol;

namespace {

bool isHeld;
bool isAllowed; /* as this feature left it */

void frame() {
    const bool allowed = !noIdleCamera && !isHeld;
    isHeld = false;
    if (allowed == isAllowed || !areKnown(idleCameraNeeds)) {
        return;
    }
    if (memory::write<uint8_t>(menu::addresses::idleCameraAllowed.get(), allowed ? 1 : 0)) {
        isAllowed = allowed;
    }
}

constexpr Setting settings[] = {{"no_idle_camera", noIdleCamera, false}};

} // namespace

bool noIdleCamera;

void holdIdleCamera() {
    isHeld = true;
}

const Feature idleCameraFeature = {
    .settings = settings,
    .init = [] { isAllowed = false; }, /* it may still be off from the last time */
    .frame = frame,
};
