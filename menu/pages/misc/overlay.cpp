#include "misc/misc.hpp"

#include "common/screen_box.hpp"
#include "misc/frame_rate.hpp"

#include "ol/box.hpp"

using namespace ol;

namespace {

constexpr uint32_t plain = 0xD2D2D2;
constexpr uint32_t unknown = 0xB4B4B4;
constexpr uint32_t good = 0x5CE07A;
constexpr uint32_t fair = 0xFFC83C;
constexpr uint32_t poor = 0xFF4B4B;

/* --- Measuring ------------------------------------------------------------------------------- */

/* Keeps how long each of the last frames took. */
class FrameMeter {
  public:
    static constexpr int32_t most = 600; /* 10 seconds at 60 FPS */

    void reset() { *this = {}; }

    void addFrame() {
        constexpr uint64_t window = 500'000; /* microseconds between two new numbers */
        constexpr uint64_t stall = 3'000'000; /* a longer gap is a pause, not a slow frame */
        const uint64_t now = clockMicroseconds();
        const uint64_t before = last_;
        if (now == 0) {
            return;
        }
        last_ = now;
        /* A clock that went backwards also lands here, as a huge unsigned gap. */
        if (before == 0 || now - before > stall) {
            sinceSummary_ = 0;
            framesSince_ = 0;
            return;
        }
        times_[next_] = static_cast<uint32_t>(now - before);
        next_ = (next_ + 1) % most;
        used_ += used_ < most ? 1 : 0;
        sinceSummary_ += now - before;
        framesSince_++;
        if (sinceSummary_ >= window) {
            summarize();
        }
    }

    /* In frames per second, or 0 before the first measurement. */
    [[nodiscard]] int32_t rate() const { return rate_; }

    /* The time a frame takes. */
    [[nodiscard]] float milliseconds() const { return milliseconds_; }

    /* The rate in the slowest hundredth of the frames, or 0 until there are enough. */
    [[nodiscard]] int32_t low() const { return low_; }

    /* How long the slowest frame took, in milliseconds. */
    [[nodiscard]] float slowest() const { return slowest_; }

    /* The time of an earlier frame, 0 for the last one. In milliseconds, or 0 when there was none. */
    [[nodiscard]] float before(int32_t frames) const {
        return frames < used_ ? inMilliseconds(times_[(next_ + most - 1 - frames) % most]) : 0.0F;
    }

  private:
    static constexpr uint64_t second = 1'000'000;
    static constexpr int32_t fewest = 100; /* frames, for a hundredth of them */

    static float inMilliseconds(uint64_t time) { return static_cast<float>(time) / 1000.0F; }

    void summarize() {
        rate_ = static_cast<int32_t>(((framesSince_ * second) + (sinceSummary_ / 2)) / sinceSummary_);
        milliseconds_ = inMilliseconds(sinceSummary_) / static_cast<float>(framesSince_);
        sinceSummary_ = 0;
        framesSince_ = 0;

        uint32_t slow[most / fewest] = {}; /* the slowest first */
        const int32_t wanted = used_ / fewest;
        for (int32_t i = 0; i < used_; i++) {
            uint32_t time = times_[i];
            for (int32_t place = 0; place < (wanted > 0 ? wanted : 1); place++) {
                if (time > slow[place]) {
                    const uint32_t other = slow[place];
                    slow[place] = time;
                    time = other;
                }
            }
        }
        slowest_ = inMilliseconds(slow[0]);
        uint64_t sum = 0;
        for (int32_t i = 0; i < wanted; i++) {
            sum += slow[i];
        }
        low_ = sum > 0 ? static_cast<int32_t>(((static_cast<uint64_t>(wanted) * second) + (sum / 2)) / sum) : 0;
    }

    uint32_t times_[most] = {}; /* microseconds */
    int32_t next_ = 0;
    int32_t used_ = 0;
    uint64_t last_ = 0;
    uint64_t sinceSummary_ = 0;
    uint64_t framesSince_ = 0;
    int32_t rate_ = 0;
    float milliseconds_ = 0.0F;
    int32_t low_ = 0;
    float slowest_ = 0.0F;
};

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

FrameMeter meter;
Sensor cpu(cpuTemperature, degreeLimits);
Sensor chip(chipTemperature, degreeLimits);
Sensor fan(fanSpeed, {.fair = 60, .poor = 85});

/* --- Where it goes --------------------------------------------------------------------------- */

struct Place {
    float x;
    float y; /* of the first line; for one at the bottom, where it ends */
    Align align;
    bool goesUp;
};

constexpr const char *placeNames[] = {"Beside the minimap", "Top left", "Top middle", "Top right", "Bottom right",
                                      nullptr};
constexpr float width = 760.0F;
constexpr float margin = 60.0F;
constexpr Place places[] = {
    {.x = 688.0F, .y = 1820.0F, .align = Align::Left, .goesUp = true},
    {.x = margin, .y = margin, .align = Align::Left, .goesUp = false},
    {.x = (stageWidth - width) / 2.0F, .y = margin, .align = Align::Center, .goesUp = false},
    {.x = stageWidth - margin - width, .y = margin, .align = Align::Right, .goesUp = false},
    {.x = stageWidth - margin - width, .y = stageHeight - margin, .align = Align::Right, .goesUp = true},
};
static_assert(count(placeNames) == count(places) + 1, "one name for each place");

constexpr const char *sizeNames[] = {"Small", "Normal", "Large", nullptr};
constexpr float scales[] = {0.75F, 1.0F, 1.3F};
constexpr int32_t normalSize = 1;

int32_t chosenPlace;
int32_t chosenSize = normalSize;

/* Puts one line after the other, without gaps for those that are switched off. */
class Stack {
  public:
    void start() {
        place_ = places[chosenPlace];
        scale_ = scales[chosenSize];
        y_ = place_.y;
    }

    void add(List<const TextSpan> spans, float height = 50.0F) {
        constexpr int32_t mostSpans = 4;
        TextSpan scaled[mostSpans];
        const int32_t used = spans.size() < mostSpans ? spans.size() : mostSpans;
        for (int32_t i = 0; i < used; i++) {
            scaled[i] = spans[i];
            scaled[i].size = static_cast<int32_t>((static_cast<float>(spans[i].size) * scale_) + 0.5F);
        }
        const TextBox box = {
            .x = place_.x, .y = take(height), .width = width, .height = height * scale_, .align = place_.align};
        showOverlayText(box, {scaled, used});
    }

    void add(const char *name, const char *text, uint32_t color) {
        const TextSpan spans[] = {
            {.text = name, .size = 26, .color = plain},
            {.text = text, .size = 32, .color = color},
        };
        add(spans);
    }

    /* Room for a picture, as a part of the screen. */
    ScreenBox addPicture(float wide, float height) {
        const float across = wide * scale_;
        const float free = width - across;
        const float x = place_.x + (place_.align == Align::Left ? 0.0F : free * (place_.align == Align::Right ? 1.0F : 0.5F));
        const float y = take(height);
        return {
            .left = x / stageWidth,
            .top = y / stageHeight,
            .right = (x + across) / stageWidth,
            .bottom = (y + (height * scale_)) / stageHeight,
        };
    }

  private:
    float take(float height) {
        const float step = height * scale_;
        const float top = place_.goesUp ? y_ - step : y_;
        y_ = place_.goesUp ? top : y_ + step;
        return top;
    }

    Place place_ = places[0];
    float scale_ = 1.0F;
    float y_ = 0.0F;
};

Stack stack;

/* --- Frame rate ------------------------------------------------------------------------------ */

bool showRate;
bool showFrameTime;
bool showLows;
bool showGraph;

/* Compared with what the game aims for, which is 30 or 60. */
uint32_t colorOf(int32_t rate) {
    const int32_t limit = frameRateLimit();
    if (rate == 0) {
        return unknown;
    }
    if (rate * 15 >= limit * 14) {
        return good;
    }
    return rate * 3 >= limit * 2 ? fair : poor;
}

void drawRate() {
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
        {.text = unit, .size = 26, .color = plain},
    };
    stack.add(spans, 68.0F);
}

void drawLows() {
    const int32_t low = meter.low();
    char number[16];
    char slowest[32];
    TextWriter numberText(number);
    TextWriter slowestText(slowest);
    if (low > 0) {
        numberText.append(low);
        slowestText.append("   SLOWEST  ").appendFixed(meter.slowest(), 1).append(" ms");
    } else {
        numberText.append("--");
    }
    const TextSpan spans[] = {
        {.text = "1% LOW  ", .size = 26, .color = plain},
        {.text = number, .size = 32, .color = colorOf(low)},
        {.text = slowest, .size = 26, .color = plain},
    };
    stack.add(spans);
}

/* A bar for each of the last frames, the newest on the right. A line shows how long one may take. */
void drawGraph() {
    constexpr int32_t bars = 60;
    constexpr float wide = 420.0F;
    constexpr float height = 90.0F;
    constexpr float frames = 3.0F; /* as many times as long as it may take is the top */
    constexpr uint32_t back = 0x101010;
    constexpr uint32_t line = 0xFFFFFF;
    constexpr float lineHeight = 2.0F / stageHeight;
    const ScreenBox box = stack.addPicture(wide, height);
    const float room = box.bottom - box.top;
    const float step = (box.right - box.left) / static_cast<float>(bars);
    const float wanted = 1000.0F / static_cast<float>(frameRateLimit());
    drawBlock(box, back);
    for (int32_t i = 0; i < bars; i++) {
        const float time = meter.before(bars - 1 - i);
        if (time <= 0.0F) {
            continue;
        }
        const float left = box.left + (step * static_cast<float>(i));
        const float part = clamp(time / (wanted * frames), 0.0F, 1.0F);
        const auto rate = static_cast<int32_t>((1000.0F / time) + 0.5F);
        drawBlock({.left = left, .top = box.bottom - (room * part), .right = left + (step * 0.8F), .bottom = box.bottom},
                  colorOf(rate > 0 ? rate : 1));
    }
    const float y = box.bottom - (room / frames);
    drawBlock({.left = box.left, .top = y - lineHeight, .right = box.right, .bottom = y}, line);
}

/* --- The console ----------------------------------------------------------------------------- */

bool showCpu;
bool showChip;
bool showFan;
int32_t degreeUnit;

constexpr const char *degreeNames[] = {"Celsius", "Fahrenheit", nullptr};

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

void drawSensor(Sensor &sensor, const char *name, void (*write)(TextWriter &out, int32_t value)) {
    sensor.update();
    char number[16];
    TextWriter out(number);
    if (sensor.value() > 0) {
        write(out, sensor.value());
    } else {
        out.append("--");
    }
    stack.add(name, number, sensor.color());
}

/* --- The world ------------------------------------------------------------------------------- */

bool showPolice;
bool showPosition;
bool showTime;
bool showNearby;

void drawPolice(const Player &player) {
    constexpr float lostSight = 0.5F; /* seconds; shorter gaps come and go during a chase */
    const int32_t stars = player.wantedLevel();
    char status[48];
    TextWriter out(status);
    uint32_t color = good;
    if (stars == 0 && !menu::natives::policeActive.call<bool>(player, 0, 1)) {
        out.append("Calm");
    } else {
        if (stars > 0) {
            out.append(stars, stars == 1 ? " star, " : " stars, ");
        }
        const auto hidden = menu::natives::policeHiddenTime.call<float>(player, 0, 1);
        if (hidden > lostSight) {
            out.append("searching for you, ", static_cast<int32_t>(hidden), " s");
            color = fair;
        } else {
            out.append("chasing you");
            color = poor;
        }
    }
    stack.add("POLICE  ", status, color);
}

void drawPosition(const Player &player) {
    const Vec3 place = player.position();
    char text[64];
    TextWriter(text).appendFixed(place.x, 1).append("  ").appendFixed(place.y, 1).append("  ").appendFixed(place.z, 1);
    stack.add("POSITION  ", text, plain);
}

void drawTime() {
    const TimeOfDay now = World::time();
    char text[16];
    TextWriter(text).append(now.hour, now.minute < 10 ? ":0" : ":", now.minute);
    stack.add("GAME TIME  ", text, plain);
}

int32_t countNear(EntityKind kind) {
    constexpr float reach = 150.0F; /* metres */
    static int32_t found;
    found = 0;
    eachObjectNear(kind, reach, [](uintptr_t /*object*/) { found++; });
    return found;
}

/* Busy places are what costs frames, so this belongs to the frame rate. */
void drawNearby() {
    constexpr uint32_t interval = 30; /* frames */
    static int32_t people;
    static int32_t vehicles;
    if (frameNumber() % interval == 0) {
        people = countNear(EntityKind::Person);
        vehicles = countNear(EntityKind::Vehicle);
    }
    char text[48];
    TextWriter(text).append(people, people == 1 ? " person, " : " people, ")
        .append(vehicles, vehicles == 1 ? " vehicle" : " vehicles");
    stack.add("NEARBY  ", text, plain);
}

/* --- All of it ------------------------------------------------------------------------------- */

constexpr auto policeNeeds = needs<natives::wantedLevel, menu::natives::policeActive, menu::natives::policeHiddenTime>;
constexpr auto graphNeeds = needs<menu::natives::drawBar>;
constexpr auto timeNeeds = needs<World::timeNeeds>;
constexpr auto nearNeeds = needs<nearbyNeeds>;

void draw() {
    const Player player = Player::current();
    stack.start();
    if (showRate) {
        drawRate();
    }
    if (showLows) {
        drawLows();
    }
    if (showGraph && areKnown(graphNeeds)) {
        drawGraph();
    }
    if (showChip) {
        drawSensor(chip, "GPU  ", writeDegrees);
    }
    if (showCpu) {
        drawSensor(cpu, "CPU  ", writeDegrees);
    }
    if (showFan) {
        drawSensor(fan, "FAN  ", writePercent);
    }
    if (showNearby && areKnown(nearNeeds)) {
        drawNearby();
    }
    if (showTime && areKnown(timeNeeds)) {
        drawTime();
    }
    if (showPosition && player) {
        drawPosition(player);
    }
    if (showPolice && player && areKnown(policeNeeds)) {
        drawPolice(player);
    }
}

constexpr Setting settings[] = {
    {"fps", showRate, false},
    {"frame_time", showFrameTime, false},
    {"fps_lows", showLows, false},
    {"fps_graph", showGraph, false},
    {"cpu_temperature", showCpu, false},
    {"gpu_temperature", showChip, false},
    {"fan_speed", showFan, false},
    {"temperature_unit", degreeUnit, degreeNames, 0},
    {"police_status", showPolice, false},
    {"overlay_position", showPosition, false},
    {"overlay_time", showTime, false},
    {"overlay_nearby", showNearby, false},
    {"overlay_place", chosenPlace, placeNames, 0},
    {"overlay_size", chosenSize, sizeNames, normalSize},
};

constexpr Item items[] = {
    Section("Frame rate"),
    Toggle("FPS", showRate).about("How many pictures the game shows in each second. Green is close to its limit."),
    Toggle("Frame time (ms)", showFrameTime).about("How long one picture takes. Only shown together with FPS."),
    Toggle("1% low and slowest frame", showLows)
        .about("The rate in the slowest moments of the last 600 frames. It shows stutter that FPS hides."),
    Toggle("Frame time graph", showGraph)
        .needs(graphNeeds)
        .about("The last 60 frames. Bars up to the white line are on time."),
    Section("Console"),
    Toggle("CPU temperature", showCpu),
    Toggle("GPU temperature (whole chip)", showChip),
    Toggle("Fan speed", showFan),
    Choice("Temperature unit", degreeUnit, degreeNames),
    Section("Game"),
    Toggle("People and vehicles nearby", showNearby).needs(nearNeeds).about("Within 150 m."),
    Toggle("Game time", showTime).needs(timeNeeds),
    Toggle("Position", showPosition),
    Toggle("Police status", showPolice)
        .needs(policeNeeds)
        .about("Tells you if the police chase you or search for you, and for how long."),
    Section("Look"),
    Choice("Place", chosenPlace, placeNames),
    Choice("Size", chosenSize, sizeNames),
};

} // namespace

const Feature overlayFeature = {
    .settings = settings,
    .init = [] { meter.reset(); },
    .background = [] { meter.addFrame(); },
    .frame = draw,
};

const Page overlayPage = {.title = "Overlay Menu", .items = items};
