#include "vehicle/instrument.hpp"

#include "vehicle/dashboard.hpp"

#include "ol/gfx.hpp"

using namespace ol;

namespace instrument {

namespace {

constexpr uint32_t white = 0xFFFFFF;
constexpr uint32_t soft = 0xD2D2D2;
constexpr uint32_t dark = 0x0C0C12;
constexpr uint32_t nitrousColour = 0x5DD5F0; /* the game's own for it, COLOR_METER_FILL_VEHICLE_BOOST */
constexpr uint32_t danger = 0xFF3D3D;        /* the red part where both colours are in use for the rest */
constexpr float halfCapital = 0.35F;         /* half of the height of a capital letter or a digit, in sizes */

/* From here on an engine is near its end. The game only tells how fast it can go, not where its dashboard has the red
 * part, so this is about where that starts in most cars. */
constexpr float hotPart = 0.85F;

struct Look {
    Box extent;
    Colours colours = {};
};

/* In the order of Style. */
constexpr Look looks[] = {
    {},
    {.extent = {.width = 648.0F, .height = 324.0F}, .colours = {.left = white, .right = 0xFF3D3D}},
    {.extent = {.width = 480.0F, .height = 208.0F}, .colours = {.left = white, .right = 0xFF4B4B}},
    /* Its red part is `danger`. */
    {.extent = {.width = 500.0F, .height = 500.0F}, .colours = {.left = white, .right = white}},
    {.extent = {.width = 520.0F, .height = 520.0F}, .colours = {.left = 0xFF7A2E, .right = 0xF0352B}},
};
static_assert(count(looks) == static_cast<int32_t>(Style::Classic) + 1, "every style needs its look");

/* --- Between the threads -------------------------------------------------------------------------- */

struct Shown {
    Reading reading;
    uint32_t frame = 0;
    uint64_t time = 0;
};

/* The tick writes one of them while the render thread reads the other. */
Shown shown[2];
int32_t latest;

void publish(const Shown &next) {
    const int32_t place = 1 - __atomic_load_n(&latest, __ATOMIC_RELAXED);
    shown[place] = next;
    __atomic_store_n(&latest, place, __ATOMIC_RELEASE);
}

/* Again when the tick published another one meanwhile, as it may then write to the one that was read. */
Shown newest() {
    constexpr int32_t mostTries = 3;
    for (int32_t i = 0; i < mostTries; i++) {
        const int32_t place = __atomic_load_n(&latest, __ATOMIC_ACQUIRE);
        const Shown copy = shown[place];
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (__atomic_load_n(&latest, __ATOMIC_RELAXED) == place) {
            return copy;
        }
    }
    return {};
}

/* Not in a loading screen, a pause or a scene, where nothing new comes. */
bool isFresh(const Shown &last) {
    constexpr uint32_t mostFrames = 2;
    constexpr uint64_t longestFrame = 300'000; /* microseconds */
    return last.reading.style != Style::None && frameNumber() - last.frame <= mostFrames &&
           clockMicroseconds() - last.time <= longestFrame;
}

/* --- Drawing -------------------------------------------------------------------------------------- */

struct Point {
    float x = 0.0F;
    float y = 0.0F;
};

/* For shapes of any form, on the graphics of a shape: begin one, add polygons, and end it. Those of one shape may not
 * cover each other. */
void beginPolygons(const gfx::Object &pen, uint32_t color, double alpha = 1.0) {
    pen.call("beginFill", color, alpha);
}

void addPolygon(const gfx::Object &pen, List<const Point> corners) {
    for (int32_t i = 0; i < corners.size(); i++) {
        pen.call(i == 0 ? "moveTo" : "lineTo", corners[i].x, corners[i].y);
    }
}

void endPolygons(const gfx::Object &pen) {
    pen.call("endFill");
}

/* A bar from one distance from the middle to another, at an angle like that of a clock. */
struct Ray {
    float angle;
    float from;
    float to;
    float halfFrom; /* half of its width there */
    float halfTo;
};

/* A part of a ring, also clockwise from the top. */
struct Arc {
    float inner;
    float outer;
    float from;
    float to;
};

/* The game destroys them together with the movie. */
class Instrument {
  public:
    void render(const Reading &reading);

    void hide() const {
        if (isReady_) {
            layer_.setVisible(false);
        }
    }

    void forget() { __builtin_memset(static_cast<void *>(this), 0, sizeof *this); }

    void leave() {
        if (isReady_) {
            root_.removeChild(layer_);
            release();
        }
        forget();
    }

  private:
    static constexpr int32_t mostTexts = 14; /* for Classic */

    /* The others make do with fewer, and only what a style needs is made. */
    static constexpr int32_t textsOf(Style style) {
        if (style == Style::Classic) {
            return mostTexts;
        }
        return style == Style::Festival ? 4 : 3;
    }

    bool prepare(Style style);
    bool build(Style style);
    void release();

    /* Places and lengths are those of the style at its normal size. */
    [[nodiscard]] float x(float place) const { return reading_.x + (place * reading_.size); }
    [[nodiscard]] float y(float place) const { return reading_.y + (place * reading_.size); }
    [[nodiscard]] float length(float size) const { return size * reading_.size; }
    [[nodiscard]] Point at(float across, float down) const { return {.x = x(across), .y = y(down)}; }
    [[nodiscard]] Box at(const Box &box) const {
        return {.x = x(box.x), .y = y(box.y), .width = length(box.width), .height = length(box.height)};
    }

    [[nodiscard]] bool isHot() const { return reading_.hasRevs && reading_.part >= hotPart; }

    struct Line {
        float x;
        float middle; /* of the capital letters and digits */
        float size;
        Align align = Align::Center;
        uint32_t color = white;
    };

    template <size_t N> static void writeHtml(char (&html)[N], const char *text, const Line &line, int32_t size);
    void write(const char *text, const Line &line);
    void writeNumber(int32_t number, const Line &line);

    void writeGearLetter(const Line &line);

    void drawDigit(int32_t digit, float left, float top, float unit, float slant) const;
    void addRay(const gfx::Object &pen, const Ray &ray) const;
    void drawArc(const Arc &arc, uint32_t color, double alpha = 1.0) const;

    void drawSlim();
    void drawStreet();
    void drawSpeed() const;
    void drawGear() const;
    void drawFestival();
    void drawClassic();

    gfx::Object root_;
    gfx::Object layer_;
    gfx::Shape back_;
    gfx::Object pen_;  /* draws on it */
    gfx::Shape front_; /* above the texts, for Classic */
    gfx::Object frontPen_;
    gfx::Gradient gradient_; /* for Festival */
    gfx::TextShadow shadow_;
    gfx::Text texts_[mostTexts];
    int32_t made_ = 0; /* of the texts */
    int32_t used_ = 0; /* of them in this render */
    bool hasFront_ = false;
    bool hasGradient_ = false;
    bool isReady_ = false;
    int32_t tries_ = 0;
    Reading reading_;
};

bool Instrument::build(Style style) {
    if (!isReady_) {
        isReady_ = root_.openRoot() && layer_.create("flash.display.Sprite") && root_.addChild(layer_) &&
                   back_.create(layer_) && pen_.openMember(back_, "graphics") && shadow_.create();
        if (!isReady_) {
            return false;
        }
    }
    for (; made_ < textsOf(style); made_++) {
        if (!texts_[made_].create(layer_, shadow_)) {
            return false;
        }
    }
    hasFront_ =
        hasFront_ || (style == Style::Classic && front_.create(layer_) && frontPen_.openMember(front_, "graphics"));
    hasGradient_ = hasGradient_ || (style == Style::Festival && gradient_.create());
    return (hasFront_ || style != Style::Classic) && (hasGradient_ || style != Style::Festival);
}

bool Instrument::prepare(Style style) {
    constexpr int32_t mostTries = 3;
    if (tries_ >= mostTries) {
        return false;
    }
    if (build(style)) {
        return true;
    }
    log("speedometer: the game does not make its objects");
    const int32_t tries = tries_ + 1;
    leave();
    tries_ = tries;
    return false;
}

void Instrument::release() {
    frontPen_.release();
    front_.releaseShape();
    gradient_.release();
    for (gfx::Text &text : texts_) {
        text.release();
    }
    shadow_.release();
    pen_.release();
    back_.releaseShape();
    layer_.release();
    root_.release();
}

/* Only for the letters and digits of an instrument, which HTML has no other meaning for. */
template <size_t N> void Instrument::writeHtml(char (&html)[N], const char *text, const Line &line, int32_t size) {
    constexpr int32_t condensed = 30;                            /* the font of the menu, as the game counts them */
    constexpr const char *sides[] = {"left", "center", "right"}; /* in the order of Align */
    const char *const side = sides[static_cast<int32_t>(line.align)];
    TextWriter out(html);
    out.append("<p align=\"", side, R"("><font face="$font)", condensed, R"(" size=")", size, R"(" color=")");
    out.append(HexColor{line.color}).append("\">", text, "</font></p>");
}

void Instrument::write(const char *text, const Line &line) {
    constexpr float middleOfField = 0.725F; /* of the letters, in sizes */
    constexpr float fieldHeight = 1.5F;
    constexpr float width = 500.0F;
    if (used_ >= made_) {
        return;
    }
    const float left = width * 0.5F * static_cast<float>(line.align); /* in the order of Align */
    const Box box = {
        .x = x(line.x - left),
        .y = y(line.middle - (line.size * middleOfField)),
        .width = length(width),
        .height = length(line.size * fieldHeight),
    };
    char html[160];
    writeHtml(html, text, line, static_cast<int32_t>(length(line.size) + 0.5F));
    texts_[used_++].place(html, box);
}

void Instrument::writeNumber(int32_t number, const Line &line) {
    char text[16];
    TextWriter(text).append(number);
    write(text, line);
}

/* --- Slim: the number, the gear and a line ------------------------------------------------------- */

/* A letter backwards, in neutral, and for the only way forwards of an electric vehicle. */
void writeGear(TextWriter &out, int32_t gear) {
    switch (gear) {
    case Dashboard::reverse:
        out.append("R");
        break;
    case Dashboard::neutral:
        out.append("N");
        break;
    case Dashboard::drive:
        out.append("D");
        break;
    default:
        out.append(gear);
        break;
    }
}

void Instrument::writeGearLetter(const Line &line) {
    char text[16];
    TextWriter out(text);
    writeGear(out, reading_.gear);
    write(text, line);
}

void Instrument::drawSlim() {
    constexpr Box card = {.width = 480.0F, .height = 208.0F};
    constexpr Box line = {.x = 40.0F, .y = 160.0F, .width = 400.0F, .height = 12.0F};
    constexpr Box tank = {.x = 40.0F, .y = 182.0F, .width = 400.0F, .height = 8.0F};
    constexpr float round = 6.0F;
    constexpr float size = 162.0F;
    constexpr float unitSize = 56.0F;
    constexpr float middle = 86.0F;
    back_.drawRound(at(card), length(28.0F), dark, 0.78);
    writeNumber(reading_.speed, {.x = line.x, .middle = middle, .size = size, .align = Align::Left});
    write(reading_.unit, {
                             .x = line.right(),
                             .middle = middle + ((size - unitSize) * halfCapital),
                             .size = unitSize,
                             .align = Align::Right,
                             .color = soft,
                         });
    if (reading_.hasGear) {
        constexpr float gearSize = 86.0F;
        writeGearLetter({
            .x = line.right(),
            .middle = middle - ((size - gearSize) * halfCapital),
            .size = gearSize,
            .align = Align::Right,
            .color = isHot() ? reading_.right : reading_.left,
        });
    }
    const auto drawLine = [&](const Box &box, float part, uint32_t color) {
        Box filled = box;
        filled.width = box.width * part;
        back_.drawRound(at(box), length(round), white, 0.24);
        if (filled.width >= box.height) {
            back_.drawRound(at(filled), length(round), color);
        }
    };
    drawLine(line, reading_.part, isHot() ? reading_.right : reading_.left);
    if (reading_.hasNitrous) {
        drawLine(tank, reading_.nitrous, nitrousColour);
    }
}

/* --- Street: slanted digits under blocks that rise ----------------------------------------------- */

/* The digits, 12 wide and 20 high. Each is one line around it; what is open inside is walked around the other way. */
using Corner = int8_t[2];

// clang-format off
constexpr Corner zero[] = {{4, 4}, {4, 16}, {8, 16}, {8, 4}, {4, 4}, {3, 0}, {9, 0}, {12, 3}, {12, 17}, {9, 20}, {3, 20}, {0, 17}, {0, 3}, {3, 0}};
constexpr Corner one[] = {{2, 4}, {6, 0}, {9, 0}, {9, 20}, {5, 20}, {5, 6}, {2, 7}};
constexpr Corner two[] = {{0, 3}, {3, 0}, {9, 0}, {12, 3}, {12, 9}, {9, 12}, {4, 12}, {4, 16}, {12, 16}, {12, 20}, {0, 20}, {0, 11}, {3, 8}, {8, 8}, {8, 4}, {4, 4}, {4, 6}, {0, 6}};
constexpr Corner three[] = {{0, 3}, {3, 0}, {9, 0}, {12, 3}, {12, 8}, {10, 10}, {12, 12}, {12, 17}, {9, 20}, {3, 20}, {0, 17}, {0, 14}, {4, 14}, {4, 16}, {8, 16}, {8, 12}, {3, 12}, {3, 8}, {8, 8}, {8, 4}, {4, 4}, {4, 6}, {0, 6}};
constexpr Corner four[] = {{0, 0}, {4, 0}, {4, 9}, {8, 9}, {8, 0}, {12, 0}, {12, 20}, {8, 20}, {8, 13}, {0, 13}};
constexpr Corner five[] = {{0, 0}, {12, 0}, {12, 4}, {4, 4}, {4, 8}, {9, 8}, {12, 11}, {12, 17}, {9, 20}, {3, 20}, {0, 17}, {0, 14}, {4, 14}, {4, 16}, {8, 16}, {8, 12}, {0, 12}};
constexpr Corner six[] = {{4, 12}, {4, 16}, {8, 16}, {8, 12}, {4, 12}, {4, 8}, {9, 8}, {12, 11}, {12, 17}, {9, 20}, {3, 20}, {0, 17}, {0, 3}, {3, 0}, {9, 0}, {12, 3}, {12, 6}, {8, 6}, {8, 4}, {4, 4}};
constexpr Corner seven[] = {{0, 0}, {12, 0}, {12, 4}, {7, 20}, {3, 20}, {8, 4}, {0, 4}};
constexpr Corner eight[] = {{4, 4}, {4, 8}, {4, 12}, {4, 16}, {8, 16}, {8, 12}, {4, 12}, {4, 8}, {8, 8}, {8, 4}, {4, 4}, {3, 0}, {9, 0}, {12, 3}, {12, 8}, {10, 10}, {12, 12}, {12, 17}, {9, 20}, {3, 20}, {0, 17}, {0, 12}, {2, 10}, {0, 8}, {0, 3}, {3, 0}};
constexpr Corner reverse[] = {{4, 4}, {4, 9}, {8, 9}, {8, 4}, {4, 4}, {0, 0}, {9, 0}, {12, 3}, {12, 10}, {10, 12}, {12, 20}, {8, 20}, {6, 13}, {4, 13}, {4, 20}, {0, 20}, {0, 0}};
constexpr Corner neutral[] = {{0, 0}, {4, 0}, {8, 10}, {8, 0}, {12, 0}, {12, 20}, {8, 20}, {4, 10}, {4, 20}, {0, 20}};
constexpr Corner forwards[] = {{4, 4}, {4, 16}, {7, 16}, {8, 15}, {8, 5}, {7, 4}, {4, 4}, {0, 0}, {8, 0}, {12, 4}, {12, 16}, {8, 20}, {0, 20}, {0, 0}};
// clang-format on
constexpr List<const Corner> digits[] = {
    zero, one, two, three, four, five, six, seven, eight, six, reverse, neutral, forwards,
};
constexpr int32_t letterReverse = 10; /* their places in the list */
constexpr int32_t letterNeutral = 11;
constexpr int32_t letterDrive = 12;
constexpr float digitWidth = 12.0F;
constexpr float digitHeight = 20.0F;

/* Between beginPolygons and endPolygons. */
void Instrument::drawDigit(int32_t digit, float left, float top, float unit, float slant) const {
    constexpr int32_t most = 32;
    constexpr int32_t nine = 9; /* a six upside down */
    Point corners[most];
    int32_t used = 0;
    for (const Corner &corner : digits[digit]) {
        const auto across =
            static_cast<float>(digit == nine ? static_cast<int32_t>(digitWidth) - corner[0] : corner[0]);
        const auto down = static_cast<float>(digit == nine ? static_cast<int32_t>(digitHeight) - corner[1] : corner[1]);
        corners[used++] = at(left + ((((digitHeight - down) * slant) + across) * unit), top + (down * unit));
    }
    addPolygon(pen_, {corners, used});
}

constexpr float slant = 0.24F;
constexpr float letterSize = 6.0F; /* of the units above */
constexpr float lettersTop = 185.0F;

/* The place in the list for a gear below 10. */
constexpr int32_t shapeOf(int32_t gear) {
    switch (gear) {
    case Dashboard::reverse:
        return letterReverse;
    case Dashboard::neutral:
        return letterNeutral;
    case Dashboard::drive:
        return letterDrive;
    default:
        return gear;
    }
}

/* In the same letters as the speed. */
void Instrument::drawGear() const {
    constexpr float left = 458.0F;
    constexpr int32_t ten = 10;
    const int32_t gear = reading_.gear;
    beginPolygons(pen_, isHot() ? reading_.right : reading_.left);
    if (gear >= ten) { /* two small ones */
        constexpr float small = 3.4F;
        constexpr float top = lettersTop + (digitHeight * (letterSize - small));
        drawDigit(gear / ten, left - 10.0F, top, small, slant);
        drawDigit(gear % ten, left + 40.0F, top, small, slant);
    } else {
        drawDigit(shapeOf(gear), left, lettersTop, letterSize, slant);
    }
    endPolygons(pen_);
}

void Instrument::drawSpeed() const {
    /* The number goes to the left to make room for the gear. */
    constexpr float digitStep = 92.0F;
    const float digitsLeft = reading_.hasGear ? 42.0F : 76.0F;
    const int32_t number = reading_.speed < 999 ? reading_.speed : 999;
    const int32_t parts[] = {number / 100, (number / 10) % 10, number % 10};
    int32_t first = number >= 10 ? 1 : 2;
    first = number >= 100 ? 0 : first;
    for (int32_t pass = 0; pass < 2; pass++) { /* the places in front of the number stay dark */
        const bool isShown = pass == 1;
        if (!isShown && first == 0) {
            continue;
        }
        beginPolygons(pen_, white, isShown ? 1.0 : 0.13);
        for (int32_t i = 0; i < count(parts); i++) {
            if ((i >= first) == isShown) {
                drawDigit(parts[i], digitsLeft + (static_cast<float>(i) * digitStep), lettersTop, letterSize, slant);
            }
        }
        endPolygons(pen_);
    }
}

void Instrument::drawStreet() {
    constexpr int32_t blocks = 20;
    constexpr int32_t hot = 17; /* from here on they have the second colour */
    static_assert(static_cast<float>(hot) == static_cast<float>(blocks) * hotPart);
    constexpr float step = 28.8F;
    constexpr float width = 20.0F;
    constexpr float left = 44.0F;
    constexpr float base = 146.0F;
    constexpr float lowest = 22.0F;
    constexpr float highest = 146.0F;
    constexpr float tankTop = 150.0F;
    constexpr float tankBottom = 162.0F;
    constexpr float panelTop = 166.0F;
    constexpr float panelBottom = 324.0F;

    /* All slanted sides are in line with the first and the last block. */
    const auto sideAt = [](float start, float down) { return start - ((down - base) * slant); };
    constexpr float right = left + (static_cast<float>(blocks - 1) * step) + width;
    const auto drawBar = [&](float top, float bottom, float end, uint32_t color, double alpha) {
        const Point corners[] = {
            at(sideAt(left, top), top),
            at(sideAt(end, top), top),
            at(sideAt(end, bottom), bottom),
            at(sideAt(left, bottom), bottom),
        };
        beginPolygons(pen_, color, alpha);
        addPolygon(pen_, corners);
        endPolygons(pen_);
    };
    drawBar(panelTop, panelBottom, right, dark, 0.84);
    if (reading_.hasNitrous) {
        drawBar(tankTop, tankBottom, right, dark, 0.78);
        drawBar(tankTop, tankBottom, left + ((right - left) * reading_.nitrous), nitrousColour, 1.0);
    }

    const float lit = reading_.part * static_cast<float>(blocks);
    const auto full = static_cast<int32_t>(lit);
    const auto drawBlocks = [&](int32_t from, int32_t to, uint32_t color, double alpha) {
        if (from >= to) {
            return;
        }
        beginPolygons(pen_, color, alpha);
        for (int32_t i = from; i < to; i++) {
            const float along = static_cast<float>(i) / static_cast<float>(blocks - 1);
            const float height = lowest + ((highest - lowest) * along * along);
            const float x0 = left + (static_cast<float>(i) * step);
            const float x1 = x0 + width;
            const Point corners[] = {
                at(x0 + (height * slant), base - height),
                at(x1 + (height * slant), base - height),
                at(x1, base),
                at(x0, base),
            };
            addPolygon(pen_, corners);
        }
        endPolygons(pen_);
    };
    drawBlocks(full, blocks, dark, 0.78);
    drawBlocks(0, full < hot ? full : hot, reading_.left, 1.0);
    drawBlocks(hot, full, reading_.right, 1.0);
    if (full < blocks) { /* the next one comes up slowly */
        drawBlocks(full, full + 1, full < hot ? reading_.left : reading_.right,
                   static_cast<double>(lit - static_cast<float>(full)));
    }

    drawSpeed();
    if (reading_.hasGear) {
        drawGear();
        write(reading_.unit, {.x = 328.0F, .middle = 288.0F, .size = 48.0F, .align = Align::Left, .color = soft});
    } else {
        write(reading_.unit,
              {.x = 404.0F, .middle = 283.0F, .size = 64.0F, .align = Align::Left, .color = reading_.left});
    }
}

/* --- Festival: an open ring that fills with colour ----------------------------------------------- */

/* Around the middle of the style. */
void Instrument::addRay(const gfx::Object &pen, const Ray &ray) const {
    const float middle = extentOf(reading_.style).width * 0.5F;
    const float across = sin(ray.angle);
    const float up = cos(ray.angle);
    const auto corner = [&](float along, float aside) {
        return at(middle + (across * along) + (up * aside), middle - (up * along) + (across * aside));
    };
    const Point corners[] = {
        corner(ray.from, -ray.halfFrom),
        corner(ray.to, -ray.halfTo),
        corner(ray.to, ray.halfTo),
        corner(ray.from, ray.halfFrom),
    };
    addPolygon(pen, corners);
}

/* As drawRingPart, with half of the lines: they are up to half a pixel from the circle. */
void Instrument::drawArc(const Arc &arc, uint32_t color, double alpha) const {
    constexpr float longestLine = 8.0F * degree;
    constexpr int32_t most = 45;
    const float middle = extentOf(reading_.style).width * 0.5F;
    const int32_t wanted = static_cast<int32_t>((arc.to - arc.from) / longestLine) + 1;
    const int32_t lines = wanted < most ? wanted : most;
    Point corners[2 * (most + 1)];
    for (int32_t i = 0; i <= lines; i++) {
        const float angle = arc.from + ((arc.to - arc.from) * static_cast<float>(i) / static_cast<float>(lines));
        const float across = sin(angle);
        const float up = cos(angle);
        corners[i] = at(middle + (across * arc.outer), middle - (up * arc.outer));
        corners[(2 * lines) + 1 - i] = at(middle + (across * arc.inner), middle - (up * arc.inner));
    }
    beginPolygons(pen_, color, alpha);
    addPolygon(pen_, {corners, 2 * (lines + 1)});
    endPolygons(pen_);
}

/* The marks of a scale: how much is between two of them. It is `least`, or more when there would be too many. */
int32_t markStep(float end, int32_t least) {
    constexpr float most = 9.0F;
    int32_t step = least;
    while (end > most * static_cast<float>(step)) {
        step *= 2;
    }
    return step;
}

constexpr int32_t thousand = 1000;

void Instrument::drawFestival() {
    constexpr float start = -130.0F * degree;
    constexpr float sweep = 260.0F * degree;
    constexpr float middle = 250.0F;
    constexpr float outer = 238.0F;
    constexpr float inner = 212.0F;
    constexpr float redStart = start + (sweep * hotPart);
    constexpr float mark = 1.1F * degree;
    const float now = start + (sweep * reading_.part);
    const Box face = Box{.x = middle, .y = middle}.grown(outer + 10.0F);
    back_.drawEllipse(at(face), dark, 0.80);

    /* What is lit, and then the rest. The end is red only for an engine. */
    const float normalEnd = reading_.hasRevs ? redStart : start + sweep;
    const float lit = now < normalEnd ? now : normalEnd;
    if (lit > start) {
        gradient_.setColors({.left = reading_.left, .right = reading_.right});
        gradient_.place(at(face));
        back_.drawRingPart(
            {.x = x(middle), .y = y(middle), .inner = length(inner), .outer = length(outer), .from = start, .to = lit},
            gradient_);
    }
    if (lit < normalEnd) {
        drawArc({.inner = inner, .outer = outer, .from = lit, .to = normalEnd}, white, 0.24);
    }
    if (reading_.hasRevs) {
        if (now > redStart) {
            drawArc({.inner = inner, .outer = outer, .from = redStart, .to = now}, danger);
        }
        if (now < start + sweep) {
            drawArc({.inner = inner, .outer = outer, .from = now > redStart ? now : redStart, .to = start + sweep},
                    danger, 0.45);
        }
        const int32_t step = markStep(reading_.end, thousand);
        beginPolygons(pen_, dark);
        for (int32_t revs = step; static_cast<float>(revs) < reading_.end; revs += step) {
            addRay(pen_, {
                             .angle = start + (sweep * static_cast<float>(revs) / reading_.end),
                             .from = inner,
                             .to = outer,
                             .halfFrom = 2.5F,
                             .halfTo = 2.5F,
                         });
        }
        endPolygons(pen_);
    }
    if (reading_.hasNitrous) {
        constexpr float tankOuter = 202.0F;
        constexpr float tankInner = 191.0F;
        const float level = start + (sweep * reading_.nitrous);
        if (level > start) {
            drawArc({.inner = tankInner, .outer = tankOuter, .from = start, .to = level}, nitrousColour);
        }
        if (level < start + sweep) {
            drawArc({.inner = tankInner, .outer = tankOuter, .from = level, .to = start + sweep}, white, 0.20);
        }
    }
    drawArc({.inner = inner - 6.0F, .outer = outer + 6.0F, .from = now - mark, .to = now + mark}, white);

    writeNumber(reading_.speed, {.x = middle, .middle = 234.0F, .size = 200.0F});
    write(reading_.unit, {.x = middle, .middle = 334.0F, .size = 50.0F, .color = soft});
    if (reading_.hasRevs) { /* in hundreds, as more could not be read */
        constexpr int32_t hundred = 100;
        char text[24];
        TextWriter(text).append(static_cast<int32_t>((reading_.part * reading_.end / hundred) + 0.5F) * hundred,
                                " rpm");
        write(text, {.x = middle, .middle = 122.0F, .size = 44.0F, .color = soft});
    }
    if (reading_.hasGear) { /* between both ends of the ring */
        writeGearLetter({.x = middle, .middle = 424.0F, .size = 124.0F, .color = isHot() ? danger : reading_.right});
    }
}

/* --- Classic: a dial with a needle --------------------------------------------------------------- */

void Instrument::drawClassic() {
    constexpr float middle = 260.0F;
    constexpr float start = -120.0F * degree;
    constexpr float sweep = 240.0F * degree;
    constexpr float outer = 184.0F; /* of the marks */
    constexpr uint32_t ivory = 0xF3EBDD;
    constexpr uint32_t metal = 0xB4B6BE;
    constexpr uint32_t face = 0x15151B;
    constexpr int32_t parts = 4; /* between two labels */
    const Box point = {.x = middle, .y = middle};
    back_.drawEllipse(at(point.grown(258.0F)), 0x000000, 0.40);
    back_.drawEllipse(at(point.grown(250.0F)), metal);
    back_.drawEllipse(at(point.grown(243.0F)), face);

    /* The scale ends with a label. The engine can end before that. */
    constexpr int32_t leastSpeed = 20;
    const int32_t step = markStep(reading_.end, reading_.hasRevs ? thousand : leastSpeed);
    const auto labels =
        static_cast<int32_t>((reading_.end + static_cast<float>(step) - 1.0F) / static_cast<float>(step));
    const auto whole = static_cast<float>(labels * step);
    const auto angleOf = [&](float value) { return start + (sweep * value / whole); };
    if (reading_.hasRevs) {
        drawArc({.inner = outer - 26.0F, .outer = outer, .from = angleOf(reading_.end * hotPart), .to = start + sweep},
                reading_.right);
    }
    beginPolygons(pen_, ivory);
    for (int32_t i = 0; i <= labels * parts; i++) {
        const bool isLong = i % parts == 0;
        const float half = isLong ? 3.5F : 2.0F;
        addRay(pen_, {
                         .angle = start + (sweep * static_cast<float>(i) / static_cast<float>(labels * parts)),
                         .from = outer - (isLong ? 26.0F : 14.0F),
                         .to = outer,
                         .halfFrom = half,
                         .halfTo = half,
                     });
    }
    endPolygons(pen_);
    for (int32_t i = 0; i <= labels; i++) {
        constexpr float distance = 213.0F;
        const float angle = start + (sweep * static_cast<float>(i) / static_cast<float>(labels));
        writeNumber(i * step / (reading_.hasRevs ? thousand : 1), {
                                                                      .x = middle + (sin(angle) * distance),
                                                                      .middle = middle - (cos(angle) * distance),
                                                                      .size = reading_.hasRevs ? 50.0F : 36.0F,
                                                                      .color = ivory,
                                                                  });
    }
    if (reading_.hasRevs) {
        char scale[16];
        TextWriter(scale).append("rpm x", thousand);
        write(scale, {.x = middle, .middle = 182.0F, .size = 38.0F, .color = metal});
    }
    writeNumber(reading_.speed, {.x = middle, .middle = 343.0F, .size = 94.0F});
    write(reading_.unit, {.x = middle, .middle = 397.0F, .size = 36.0F, .color = soft});
    if (reading_.hasGear) {
        constexpr Box window = {.x = 217.0F, .y = 419.0F, .width = 86.0F, .height = 62.0F};
        back_.drawRound(at(window), length(8.0F), isHot() ? reading_.right : 0x34343E);
        writeGearLetter({.x = middle, .middle = window.y + (window.height * 0.5F), .size = 76.0F});
    }
    if (reading_.hasNitrous) { /* along the lower edge, from left to right */
        constexpr float from = 218.0F * degree;
        constexpr float to = 142.0F * degree;
        const float level = from + ((to - from) * reading_.nitrous);
        if (level < from) {
            drawArc({.inner = 227.0F, .outer = 238.0F, .from = level, .to = from}, nitrousColour);
        }
        if (level > to) {
            drawArc({.inner = 227.0F, .outer = 238.0F, .from = to, .to = level}, white, 0.20);
        }
    }

    beginPolygons(frontPen_, reading_.left);
    addRay(frontPen_, {
                          .angle = angleOf(reading_.part * reading_.end),
                          .from = -40.0F,
                          .to = outer - 4.0F,
                          .halfFrom = 8.0F,
                          .halfTo = 2.5F,
                      });
    endPolygons(frontPen_);
    front_.drawEllipse(at(point.grown(24.0F)), metal);
    front_.drawEllipse(at(point.grown(18.0F)), face);
}

void Instrument::render(const Reading &reading) {
    if (!prepare(reading.style)) {
        return;
    }
    reading_ = reading;
    used_ = 0;
    back_.clear();
    if (hasFront_) {
        front_.clear();
    }
    switch (reading.style) {
    case Style::Street:
        drawStreet();
        break;
    case Style::Slim:
        drawSlim();
        break;
    case Style::Festival:
        drawFestival();
        break;
    case Style::Classic:
        drawClassic();
        break;
    case Style::None:
        break;
    }
    for (int32_t i = used_; i < made_; i++) {
        texts_[i].setVisible(false);
    }
    layer_.setVisible(true);
}

Instrument instrument; /* only for the render thread */

} // namespace

Box extentOf(Style style) {
    return looks[static_cast<int32_t>(style)].extent;
}

Colours coloursOf(Style style) {
    return looks[static_cast<int32_t>(style)].colours;
}

Colours horizonOf(Style style) {
    constexpr uint32_t pink = 0xFF2D87;
    constexpr uint32_t amber = 0xFFB13D;
    return {.left = pink, .right = style == Style::Festival ? amber : coloursOf(style).right};
}

void show(const Reading &reading) {
    publish({.reading = reading, .frame = frameNumber(), .time = clockMicroseconds()});
}

void reset() {
    publish({});
}

void render() {
    const Shown last = newest();
    if (isFresh(last)) {
        instrument.render(last.reading);
    } else {
        instrument.hide();
    }
}

void hudGone() {
    instrument.forget();
}

void leaveHud() {
    instrument.leave();
}

} // namespace instrument
