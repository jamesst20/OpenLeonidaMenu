#include "misc/misc.hpp"

using namespace ol;

namespace {

/* Averages the frame rate over half a second at a time. */
class FrameMeter {
  public:
    void reset() { *this = {}; }

    void addFrame() {
        constexpr uint64_t window = 500'000;  /* microseconds */
        constexpr uint64_t stall = 3'000'000; /* a longer gap is a pause, not a slow frame */
        const uint64_t now = clockMicroseconds();
        const uint64_t elapsed = now - start_;
        if (now == 0) {
            return;
        }
        frames_++;
        if (start_ != 0 && elapsed < window) {
            return;
        }
        /* A clock that went backwards also lands here, as a huge unsigned gap. */
        if (start_ != 0 && elapsed <= stall) {
            rate_ = static_cast<int32_t>(((frames_ * 1'000'000) + (elapsed / 2)) / elapsed);
            milliseconds_ = static_cast<float>(elapsed) / (static_cast<float>(frames_) * 1000.0F);
        }
        start_ = now;
        frames_ = 0;
    }

    /* In frames per second, or 0 before the first measurement. */
    [[nodiscard]] int32_t rate() const { return rate_; }

    /* The time a frame takes. */
    [[nodiscard]] float milliseconds() const { return milliseconds_; }

  private:
    uint64_t start_ = 0;
    uint64_t frames_ = 0;
    int32_t rate_ = 0;
    float milliseconds_ = 0.0F;
};

bool showRate;
bool showFrameTime;
FrameMeter meter;

uint32_t colorOf(int32_t rate) {
    constexpr uint32_t unknown = 0xB4B4B4;
    constexpr uint32_t good = 0x5CE07A;
    constexpr uint32_t fair = 0xFFC83C;
    constexpr uint32_t poor = 0xFF4B4B;
    if (rate == 0) {
        return unknown;
    }
    if (rate >= 28) {
        return good;
    }
    return rate >= 20 ? fair : poor;
}

void draw() {
    /* To the right of the minimap. */
    constexpr TextBox box = {.x = 688.0F, .y = 1752.0F, .width = 420.0F, .height = 68.0F};
    if (!showRate) {
        return;
    }
    const int32_t rate = meter.rate();
    char number[16];
    char unit[32];
    TextWriter numberText(number);
    TextWriter unitText(unit);
    unitText.append("  FPS");
    if (rate > 0) {
        numberText.append(rate);
    } else {
        numberText.append("--");
    }
    if (showFrameTime && rate > 0) {
        unitText.append("  ").appendFixed(meter.milliseconds(), 1).append(" ms");
    }
    const TextSpan spans[] = {
        {.text = number, .size = 46, .color = colorOf(rate)},
        {.text = unit, .size = 26, .color = 0xD2D2D2},
    };
    showOverlayText(box, spans);
}

constexpr Setting settings[] = {
    {"fps", showRate, false},
    {"frame_time", showFrameTime, false},
};

constexpr Item items[] = {
    Toggle("FPS", showRate),
    Toggle("Frame time (ms)", showFrameTime),
};

} // namespace

const Feature overlayFeature = {
    .settings = settings,
    .init = [] { meter.reset(); },
    .background = [] { meter.addFrame(); },
    .frame = draw,
};

const Page overlayPage = {.title = "Overlay Menu", .items = items};
