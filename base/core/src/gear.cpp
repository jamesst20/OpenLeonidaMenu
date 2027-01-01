#include "core/gear.hpp"

#include "ol/types.hpp"

namespace ol {

namespace {

constexpr int32_t side = 64;   /* pixels, as the game's icons have */
constexpr int32_t samples = 4; /* for each pixel, across and down */

/* Distances from the middle in pixels, and half of the width of a tooth. */
struct Gear {
    float outer;
    float inner; /* where the teeth start */
    float hole;
    float foot; /* of a tooth */
    float tip;

    [[nodiscard]] bool has(float x, float y) const {
        const float distance = (x * x) + (y * y);
        if (distance < hole * hole) {
            return false;
        }
        return distance < inner * inner || isOnTooth(x, y);
    }

  private:
    /* There are eight teeth, two at the ends of each line through the middle. */
    [[nodiscard]] bool isOnTooth(float x, float y) const {
        constexpr float half = 0.70710678F; /* the sine of 45 degrees */
        constexpr struct {
            float x;
            float y;
        } lines[] = {{.x = 1.0F, .y = 0.0F}, {.x = half, .y = half}, {.x = 0.0F, .y = 1.0F}, {.x = -half, .y = half}};
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const auto &line : lines) {
            const float along = __builtin_fabsf((x * line.x) + (y * line.y));
            const float across = __builtin_fabsf((y * line.x) - (x * line.y));
            const float part = (along - inner) / (outer - inner);
            if (along < outer && along > hole && across < foot + ((tip - foot) * part)) {
                return true;
            }
        }
        return false;
    }
};

constexpr Gear wheel = {.outer = 24.0F, .inner = 18.0F, .hole = 8.0F, .foot = 5.4F, .tip = 3.8F};
constexpr Gear edge = {.outer = 27.0F, .inner = 21.0F, .hole = 5.0F, .foot = 8.4F, .tip = 6.8F};

/* White for the wheel, which the menu then colors, and black for the edge. */
void drawPixel(int32_t x, int32_t y, uint8_t *pixel) {
    constexpr float step = 1.0F / static_cast<float>(samples);
    constexpr float start = (step - static_cast<float>(side)) * 0.5F;
    int32_t covered = 0;
    int32_t white = 0;
    for (int32_t down = 0; down < samples; down++) {
        for (int32_t across = 0; across < samples; across++) {
            const float sampleX = start + static_cast<float>(x) + (static_cast<float>(across) * step);
            const float sampleY = start + static_cast<float>(y) + (static_cast<float>(down) * step);
            covered += edge.has(sampleX, sampleY) ? 1 : 0;
            white += wheel.has(sampleX, sampleY) ? 1 : 0;
        }
    }
    const auto gray = static_cast<uint8_t>(covered > 0 ? white * 255 / covered : 0);
    pixel[0] = gray;
    pixel[1] = gray;
    pixel[2] = gray;
    pixel[3] = static_cast<uint8_t>(covered * 255 / (samples * samples));
}

} // namespace

Picture gearPicture() {
    constexpr int32_t pixelSize = 4;
    static uint8_t pixels[side * side * pixelSize];
    uint8_t *pixel = pixels;
    for (int32_t y = 0; y < side; y++) {
        for (int32_t x = 0; x < side; x++, pixel += pixelSize) {
            drawPixel(x, y, pixel);
        }
    }
    return {.data = pixels, .width = side, .height = side, .format = Picture::Format::Rgba};
}

} // namespace ol
