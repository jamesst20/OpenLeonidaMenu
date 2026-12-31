#include "misc/misc.hpp"

#include "common/police_sight.hpp"

using namespace ol;

namespace {

/* Averages the frame rate over half a second at a time. */
class FrameMeter {
  public:
    void reset() { *this = {}; }

    void addFrame() {
        constexpr uint64_t window = 500'000; /* microseconds */
        constexpr uint64_t stall = 500'000;  /* a longer frame is a pause or a loading screen */
        const uint64_t now = clockMicroseconds();
        const uint64_t passed = now - last_;
        const int32_t frames = newFrames();
        if (now == 0) {
            return;
        }
        /* A clock that went backwards also lands here, as a huge unsigned gap. */
        const bool isStart = last_ == 0 || passed > stall;
        last_ = now;
        if (isStart) {
            elapsed_ = 0;
            frames_ = 0;
            return;
        }
        elapsed_ += passed;
        frames_ += static_cast<uint64_t>(frames);
        if (elapsed_ < window) {
            return;
        }
        rate_ = static_cast<int32_t>(((frames_ * 1'000'000) + (elapsed_ / 2)) / elapsed_);
        milliseconds_ = static_cast<float>(elapsed_) / (static_cast<float>(frames_) * 1000.0F);
        elapsed_ = 0;
        frames_ = 0;
    }

    /* In frames per second, or 0 before the first measurement. */
    [[nodiscard]] int32_t rate() const { return rate_; }

    /* The time a frame takes. */
    [[nodiscard]] float milliseconds() const { return milliseconds_; }

  private:
    /* The menu does not run in every frame of the game, so this asks how many there were since the last time. */
    int32_t newFrames() {
        constexpr int32_t most = 10;
        const auto count = natives::frameCount.call<int32_t>();
        const int32_t frames = count - lastCount_;
        lastCount_ = count;
        return frames > 0 && frames <= most ? frames : 1;
    }

    uint64_t last_ = 0;    /* on the clock */
    uint64_t elapsed_ = 0; /* since the last result */
    uint64_t frames_ = 0;
    int32_t lastCount_ = 0;
    int32_t rate_ = 0;
    float milliseconds_ = 0.0F;
};

constexpr uint32_t unknown = 0xB4B4B4;
constexpr uint32_t good = 0x5CE07A;
constexpr uint32_t fair = 0xFFC83C;
constexpr uint32_t poor = 0xFF4B4B;

bool showRate;
bool showFrameTime;
bool showCpu;
bool showChip;
bool showFan;
bool showPolice;
int32_t degreeUnit;
FrameMeter meter;

/* The lines stand below each other, beside the minimap. */
class Column {
  public:
    /* The place of the next line. */
    TextBox next(float height) {
        constexpr float left = 688.0F;
        constexpr float width = 760.0F;
        const TextBox box = {.x = left, .y = bottom_, .width = width, .height = height};
        bottom_ += height;
        return box;
    }

  private:
    float bottom_ = 1752.0F; /* at first the top of the minimap */
};

constexpr float lineHeight = 50.0F;

uint32_t colorOf(int32_t rate) {
    if (rate == 0) {
        return unknown;
    }
    if (rate >= 28) {
        return good;
    }
    return rate >= 20 ? fair : poor;
}

/* --- Temperatures and the fan ----------------------------------------------------------------- */

constexpr const char *degreeNames[] = {"Celsius", "Fahrenheit", nullptr};

/* From where on a value is a bit high, and too high. */
struct Limits {
    int32_t fair;
    int32_t poor;
};

/* A sensor of the console that is read once in a while. It gives 0 while its value is not known. */
class Sensor {
  public:
    constexpr Sensor(int32_t (*read)(), Limits limits) : read_(read), limits_(limits) {}

    void update() {
        constexpr uint32_t interval = 60; /* frames */
        if (age_ == 0) {
            value_ = read_();
        }
        age_ = (age_ + 1) % interval;
    }

    [[nodiscard]] uint32_t color() const {
        if (value_ <= 0) {
            return unknown;
        }
        if (value_ >= limits_.poor) {
            return poor;
        }
        return value_ >= limits_.fair ? fair : good;
    }

    [[nodiscard]] int32_t value() const { return value_; }

  private:
    int32_t (*read_)();
    Limits limits_;
    int32_t value_ = 0;
    uint32_t age_ = 0;
};

constexpr Limits degreeLimits = {.fair = 75, .poor = 90};

Sensor cpu(cpuTemperature, degreeLimits);
Sensor chip(chipTemperature, degreeLimits);
Sensor fan(fanSpeed, {.fair = 60, .poor = 85});

void writeDegrees(TextWriter &out, int32_t degrees) {
    if (degreeUnit == 0) {
        out.append(degrees, " \u00b0C");
    } else {
        out.append((degrees * 9 / 5) + 32, " \u00b0F");
    }
}

void writePercent(TextWriter &out, int32_t percent) {
    out.append(percent, " %");
}

void drawSensor(Sensor &sensor, const char *name, void (*write)(TextWriter &out, int32_t value), Column &column) {
    sensor.update();
    char number[16];
    TextWriter out(number);
    if (sensor.value() > 0) {
        write(out, sensor.value());
    } else {
        out.append("--");
    }
    const TextSpan spans[] = {
        {.text = name, .size = 26, .color = 0xD2D2D2},
        {.text = number, .size = 32, .color = sensor.color()},
    };
    showOverlayText(column.next(lineHeight), spans);
}

void drawSensors(Column &column) {
    if (showCpu) {
        drawSensor(cpu, shownText("CPU  "), writeDegrees, column);
    }
    if (showChip) {
        drawSensor(chip, shownText("GPU  "), writeDegrees, column);
    }
    if (showFan) {
        drawSensor(fan, shownText("FAN  "), writePercent, column);
    }
}

/* --- Police ----------------------------------------------------------------------------------- */

void drawPolice(Column &column) {
    constexpr float lostSight = 0.5F; /* seconds; 0 when they have not seen the player yet */
    const Player player = Player::current();
    if (!showPolice || !player) {
        return;
    }
    const int32_t stars = player.wantedLevel();
    char status[96];
    ShownWriter out(status);
    uint32_t color = good;
    if (stars == 0) {
        out.write("Calm");
    } else {
        out.write(stars == 1 ? "{1} star" : "{1} stars", stars).append(", ");
        const auto hidden = menu::natives::policeHiddenTime.call<float>(player, 0, 1);
        color = fair;
        if (isSeenByPolice(player)) {
            out.write("chasing you");
            color = poor;
        } else if (hidden > lostSight) {
            out.write("searching for you, {1} s", static_cast<int32_t>(hidden));
        } else {
            out.write("on their way");
        }
    }
    const TextSpan spans[] = {
        {.text = shownText("POLICE  "), .size = 26, .color = 0xD2D2D2},
        {.text = status, .size = 32, .color = color},
    };
    showOverlayText(column.next(lineHeight), spans);
}

/* --- Frame rate ------------------------------------------------------------------------------ */

void drawRate(Column &column) {
    constexpr float height = 68.0F;
    if (!showRate && !showFrameTime) {
        return;
    }
    const int32_t rate = meter.rate();
    char number[16];
    char unit[32];
    TextWriter numberText(number);
    TextWriter unitText(unit);
    if (rate == 0) {
        numberText.append("--");
    } else if (showRate) {
        numberText.append(rate);
    } else {
        numberText.appendFixed(meter.milliseconds(), 1);
    }
    unitText.append(showRate ? "  FPS" : "  ms");
    if (showRate && showFrameTime && rate > 0) {
        unitText.append("  ").appendFixed(meter.milliseconds(), 1).append(" ms");
    }
    const TextSpan spans[] = {
        {.text = number, .size = 46, .color = colorOf(rate)},
        {.text = unit, .size = 26, .color = 0xD2D2D2},
    };
    showOverlayText(column.next(height), spans);
}

constexpr Setting settings[] = {
    {"fps", showRate, false},
    {"frame_time", showFrameTime, false},
    {"cpu_temperature", showCpu, false},
    {"gpu_temperature", showChip, false},
    {"fan_speed", showFan, false},
    {"police_status", showPolice, false},
    {"temperature_unit", degreeUnit, degreeNames, 0},
};

constexpr auto policeNeeds = needs<policeSightNeeds, menu::natives::policeHiddenTime>;

constexpr Item items[] = {
    Toggle("FPS", showRate).about("How many pictures the game shows in each second"),
    Toggle("Frame time", showFrameTime).about("How many milliseconds the game needs for one picture"),
    Toggle("CPU temperature", showCpu).about("How warm the processor of the console is"),
    Toggle("GPU temperature", showChip).about("How warm the whole chip is that has the graphics in it"),
    Toggle("Fan speed", showFan).about("How fast the fan of the console turns"),
    Toggle("Police status", showPolice)
        .needs(policeNeeds)
        .about("Tells you if the police chase you or search for you, and for how long"),
    Choice("Temperature unit", degreeUnit, degreeNames)
        .partOf([] { return showCpu || showChip; })
        .about("For the temperatures on the screen"),
};

} // namespace

const Feature overlayFeature = {
    .settings = settings,
    .init = [] { meter.reset(); },
    .background = [] { meter.addFrame(); },
    .frame =
        [] {
            Column column;
            drawRate(column);
            if (areKnown(policeNeeds)) {
                drawPolice(column);
            }
            drawSensors(column);
        },
};

const Page overlayPage = {.title = "Numbers on the screen", .items = items};
