#include "vehicle/speedometer.hpp"

#include "vehicle/dashboard.hpp"
#include "vehicle/instrument.hpp"
#include "vehicle/performance.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace speedometer {

namespace {

constexpr int32_t off = 0;
constexpr int32_t inMph = 2;
constexpr float mph = 2.237F;
constexpr float heightStep = 30.0F; /* how far one step of the height moves it */

constexpr TextBox boxes[] = {
    {.x = 2940.0F, .y = 1880.0F, .width = 760.0F, .height = 150.0F, .align = Align::Right},
    {.x = 1540.0F, .y = 1880.0F, .width = 760.0F, .height = 150.0F, .align = Align::Center},
    {.x = 2940.0F, .y = 1000.0F, .width = 760.0F, .height = 150.0F, .align = Align::Right},
    {.x = 2940.0F, .y = 120.0F, .width = 760.0F, .height = 150.0F, .align = Align::Right},
    {.x = 160.0F, .y = 1350.0F, .width = 760.0F, .height = 150.0F, .align = Align::Left},
};

/* --- Measuring ------------------------------------------------------------------------------------ */

/* What an instrument ends with when it follows the speed: a round number that is not below the top speed. */
float roundScale(float speed) {
    constexpr float least = 80.0F;
    constexpr float step = 40.0F;
    const auto steps = static_cast<int32_t>((speed + step - 1.0F) / step);
    const float scale = static_cast<float>(steps) * step;
    return scale > least ? scale : least;
}

/* Goes the way to `now` in about this time, in seconds. */
float ease(float shown, float now, float seconds, float time) {
    return shown + ((now - shown) * clamp(seconds / time, 0.0F, 1.0F));
}

/* What an instrument shows of the vehicle that the player is in. Its needle and digits do not jump. */
class Drive {
  public:
    void update(const Vehicle &vehicle) {
        constexpr uint32_t longestGap = 30;    /* frames */
        constexpr uint32_t framesBetween = 60; /* its parts and the menu change the top speed */
        const bool isSame = vehicle == vehicle_ && frameNumber() - frame_ <= longestGap;
        if (!isSame) {
            *this = {};
            vehicle_ = vehicle;
        }
        frame_ = frameNumber();
        const float now = vehicle.speed();
        const float seconds = isSame ? clamp(frameSeconds(), 0.0F, 0.1F) : 1.0F;
        speed_ = ease(speed_, now, seconds, speedTime);
        fastest_ = speed_ > fastest_ ? speed_ : fastest_;
        if (age_ % framesBetween == 0) {
            topSpeed_ = Performance::of(vehicle).topSpeed;
        }
        age_++;
        const Dashboard before = board_;
        board_ = Dashboard::of(vehicle, now, topSpeed_);
        const float revs = board_.hasRevs ? board_.revs / board_.most : 0.0F;
        revs_ = before.hasRevs ? ease(revs_, revs, seconds, revsTime) : revs;
        nitrous_ = before.hasNitrous ? ease(nitrous_, board_.nitrous, seconds, nitrousTime) : board_.nitrous;
    }

    void write(instrument::Reading &reading) {
        constexpr float usual = 66.0F;    /* metres per second, where the game tells no top speed */
        constexpr float highest = 500.0F; /* and anything above is none */
        const float factor = unit == inMph ? mph : kmh;
        const float topSpeed = topSpeed_ > 0.0F && topSpeed_ < highest ? topSpeed_ : usual;
        reading.unit = unitNames[unit];
        reading.speed = steady(speed_ * factor);
        reading.hasRevs = board_.hasRevs;
        reading.end = board_.hasRevs ? board_.most : roundScale((fastest_ > topSpeed ? fastest_ : topSpeed) * factor);
        reading.part = clamp(board_.hasRevs ? revs_ : speed_ * factor / reading.end, 0.0F, 1.0F);
        reading.hasGear = board_.hasGear;
        reading.gear = board_.gear;
        reading.hasNitrous = board_.hasNitrous;
        reading.nitrous = nitrous_;
    }

  private:
    static constexpr float speedTime = 0.08F; /* seconds */
    static constexpr float revsTime = 0.05F;
    static constexpr float nitrousTime = 0.15F;

    /* Without the last digit going back and forth. */
    int32_t steady(float speed) {
        const float difference = speed - static_cast<float>(number_);
        if (difference >= 1.0F || difference < -0.3F) {
            number_ = static_cast<int32_t>(speed);
        }
        return number_;
    }

    Vehicle vehicle_;
    Dashboard board_;
    float speed_ = 0.0F; /* metres per second */
    float fastest_ = 0.0F;
    float topSpeed_ = 0.0F;
    float revs_ = 0.0F; /* a part of the most */
    float nitrous_ = 0.0F;
    int32_t number_ = 0;
    uint32_t frame_ = 0;
    uint32_t age_ = 0;
};

Drive drive;

/* --- Where it is ---------------------------------------------------------------------------------- */

constexpr float sizes[] = {0.8F, 1.0F, 1.25F};

/* The game keeps its own HUD inside of these. */
constexpr float safeLeft = 192.0F;
constexpr float safeRight = stageWidth - safeLeft;
constexpr float safeTop = 108.0F;
constexpr float safeBottom = stageHeight - safeTop;

/* In the order of placeNames. */
Box placeOf(const Box &extent) {
    constexpr float aboveMap = 1420.0F; /* also above the large one */
    const float right = safeRight - extent.width;
    const float bottom = safeBottom - extent.height;
    const Box places[] = {
        {.x = right, .y = bottom},
        {.x = (stageWidth - extent.width) * 0.5F, .y = bottom},
        {.x = right, .y = (stageHeight - extent.height) * 0.5F},
        {.x = right, .y = safeTop},
        {.x = safeLeft, .y = aboveMap - extent.height},
    };
    static_assert(count(places) == count(boxes), "one for each place");
    const float up = static_cast<float>(height) * heightStep;
    return {
        .x = places[place].x,
        .y = clamp(places[place].y - up, safeTop, bottom),
        .width = extent.width,
        .height = extent.height,
    };
}

/* From the left to the right edge of the menu, with the card beside it. */
Box menuColumn() {
    constexpr float edge = 231.0F; /* from the menu to the side of the stage */
    constexpr float card = 562.0F;
    constexpr float gap = 40.0F;
    constexpr float categories = 0.62F; /* of the width of a page */
    const Theme &theme = config.theme;
    const bool hasCategories = theme.style == static_cast<int32_t>(MenuStyle::Categories);
    const float page = static_cast<float>(theme.width * theme.scale) / 100.0F;
    const float width = page * (hasCategories ? 1.0F + categories : 1.0F);
    const auto anchor = static_cast<Anchor>(theme.anchor);
    float left = stageWidth - edge - width;
    if (anchor != Anchor::Right) {
        left = anchor == Anchor::Left ? edge : (stageWidth - width) * 0.5F;
    }
    left = clamp(left + static_cast<float>(theme.offsetX), safeLeft, safeRight - width);
    const bool isCardLeft = left + (width * 0.5F) > stageWidth * 0.5F;
    return {
        .x = left - gap - (isCardLeft ? card : 0.0F),
        .width = width + card + (2.0F * gap),
        .height = stageHeight,
    };
}

/* To the side of the menu with more room. Returns false when there is none. */
bool keepAwayFromMenu(Box &box) {
    if (!isMenuOpen()) {
        return true;
    }
    const Box menu = menuColumn();
    if (box.x < menu.right() && menu.x < box.right()) {
        box.x = menu.x > stageWidth - menu.right() ? menu.x - box.width : menu.right();
    }
    return box.x >= safeLeft && box.right() <= safeRight;
}

/* --- Colours -------------------------------------------------------------------------------------- */

/* A theme can have dark ones, which are not seen on an instrument. */
uint32_t bright(uint32_t color) {
    constexpr float leastValue = 0.85F;
    constexpr float mostSaturation = 0.75F;
    Hsv hsv = hsvOf(color);
    hsv.value = hsv.value > leastValue ? hsv.value : leastValue;
    hsv.saturation = hsv.saturation < mostSaturation ? hsv.saturation : mostSaturation;
    return rgbOf(hsv);
}

instrument::Colours chosenColours(instrument::Style shown) {
    constexpr int32_t itsOwn = 0; /* in the order of colourNames */
    constexpr int32_t horizon = 2;
    if (colours == itsOwn) {
        return instrument::coloursOf(shown);
    }
    if (colours == horizon) {
        return instrument::horizonOf(shown);
    }
    return {
        .left = bright(colorOf(config.theme, ColoredPart::SelectionLeft)),
        .right = bright(colorOf(config.theme, ColoredPart::SelectionRight)),
    };
}

/* --- Showing -------------------------------------------------------------------------------------- */

void drawText(const Vehicle &vehicle) {
    constexpr uint32_t white = 0xffffff;
    constexpr uint32_t grey = 0xd2d2d2;
    char number[16];
    const Speed speed = inUnit(vehicle.speed());
    TextWriter(number).append(speed.number);
    TextBox box = boxes[place];
    box.y -= static_cast<float>(height) * heightStep;
    const TextSpan spans[] = {
        {.text = number, .size = 110, .color = white},
        {.text = shownText(speed.unit), .size = 48, .color = grey},
    };
    showOverlayText(box, spans);
}

void drawInstrument(const Vehicle &vehicle, instrument::Style shown) {
    using menu::natives::gameCameraShown;
    const bool isScene = gameCameraShown.isKnown() && !gameCameraShown.call<bool>();
    if (isScene || Player::isTeleporting() || isQuickWheelOpen()) {
        return;
    }
    drive.update(vehicle);
    const float scale = sizes[size];
    Box box = instrument::extentOf(shown);
    box.width *= scale;
    box.height *= scale;
    box = placeOf(box);
    if (!keepAwayFromMenu(box)) {
        return;
    }
    const instrument::Colours chosen = chosenColours(shown);
    instrument::Reading reading = {
        .style = shown,
        .x = box.x,
        .y = box.y,
        .size = scale,
        .left = chosen.left,
        .right = chosen.right,
    };
    drive.write(reading);
    instrument::show(reading);
}

} // namespace

int32_t unit;
const char *const unitNames[] = {"Off", "km/h", "mph", nullptr};

int32_t place;
const char *const placeNames[] = {
    "Bottom right", "Bottom centre", "Right, middle", "Top right", "Left, above the map", nullptr,
};
static_assert(count(placeNames) == count(boxes) + 1, "one name for each place");

int32_t height;

int32_t style;
const char *const styleNames[] = {"Text", "Street", "Slim", "Festival", "Classic", nullptr};
static_assert(count(styleNames) == static_cast<int32_t>(instrument::Style::Classic) + 2, "in the order of the styles");

int32_t size;
const char *const sizeNames[] = {"Small", "Normal", "Large", nullptr};
static_assert(count(sizeNames) == count(sizes) + 1, "one name for each size");

int32_t colours;
const char *const colourNames[] = {"Its own", "Menu theme", "Horizon", nullptr};

Speed inUnit(float metresPerSecond) {
    const bool isMph = unit == inMph;
    return {
        .number = static_cast<int32_t>(metresPerSecond * (isMph ? mph : kmh)),
        .unit = isMph ? " mph" : " km/h",
    };
}

void reset() {
    drive = {};
    instrument::reset();
}

void draw() {
    if (unit == off) {
        return;
    }
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        return;
    }
    if (const auto shown = static_cast<instrument::Style>(style); shown != instrument::Style::None) {
        drawInstrument(vehicle, shown);
    } else {
        drawText(vehicle);
    }
}

} // namespace speedometer
