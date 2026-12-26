#include "camera/camera.hpp"

using namespace ol;

namespace {

int32_t shake;
int32_t shakeAmount;

constexpr const char *shakeNames[] = {"Off", "Hand", "Drunk", nullptr};
constexpr uint32_t shakes[] = {0, 0xec6aa82d, 0x38208c89};
static_assert(count(shakeNames) == count(shakes) + 1, "one name for each shake");

void stopShake() {
    menu::natives::cameraStopShake.call(1);
}

/* The game ends it by itself after a while. */
void frame() {
    constexpr uint32_t shakeFrames = 10;
    if (shake != 0 && frameNumber() % shakeFrames == 0 && !menu::natives::cameraShaking.call<bool>()) {
        menu::natives::cameraShake.call(shakes[shake], static_cast<float>(shakeAmount) / 10.0F);
    }
}

constexpr IntRange amountRange = {.min = 1, .max = 30, .step = 1, .initial = 10};

constexpr Setting settings[] = {{"shake_amount", shakeAmount, amountRange}};

constexpr const OffsetId *shakeNeeds =
    needs<menu::natives::cameraShake, menu::natives::cameraShaking, menu::natives::cameraStopShake>;

constexpr Item items[] = {
    Submenu("Field of view and first person", playerCameraPage).icon(icons::eye),
    Submenu("Free, top-down and orbit camera", cameraPage).icon(icons::cctv),
    Section("Shaking"),
    Choice("Camera shake", shake, shakeNames).onChange(stopShake).needs(shakeNeeds),
    Number("Shake amount", shakeAmount, amountRange).onChange(stopShake).needs(shakeNeeds),
    Section("Back to normal"),
    Action("Reset the camera", resetCamera),
};

} // namespace

void resetCamera() {
    stopViews();
    resetPlayerCamera();
    if (shake != 0) {
        shake = 0;
        stopShake();
    }
}

const Feature shakeFeature = {.settings = settings, .frame = frame};

const Page cameraMenuPage = {.title = "Camera", .items = items};
