#include "common/lowest_is.hpp"
#include "common/picture_change.hpp"
#include "world/water_abi.hpp"
#include "world/world.hpp"

using namespace ol;

namespace {

/* --- Waves ----------------------------------------------------------------------------------- */

int32_t waves;

constexpr const char *waveNames[] = {
    "Natural", "Calm", "Light", "Medium", "Strong", "Storm", "Hurricane", nullptr,
};

/* What the game uses for its weathers. */
ShownChange waveChanges[] = {
    ShownChange(0xf6a16eb2), ShownChange(0x7aaf1f63), ShownChange(0xe6909055),
    ShownChange(0x9555cc53), ShownChange(0x204210f2), ShownChange(0x1f3a7411),
};
static_assert(count(waveNames) == count(waveChanges) + 2, "one name for each, and Natural");

/* --- The color ------------------------------------------------------------------------------- */

int32_t color;
uint32_t ownColor;

constexpr const char *colorNames[] = {
    "Natural", "Crystal clear", "Turquoise", "Deep blue", "Green",      "Muddy",
    "Red",     "Purple",        "Milky",     "Black",     "Own colour", nullptr,
};

/* How much of red, green and blue the water swallows, and how much it throws back. */
struct WaterColor {
    float swallowed[3];
    float scattered[3];
};

constexpr WaterColor colors[] = {
    {.swallowed = {0.3F, 0.08F, 0.05F}, .scattered = {0.5F, 0.7F, 0.8F}},
    {.swallowed = {60.0F, 5.0F, 8.0F}, .scattered = {40.0F, 150.0F, 170.0F}},
    {.swallowed = {160.0F, 90.0F, 15.0F}, .scattered = {4.0F, 14.0F, 90.0F}},
    {.swallowed = {70.0F, 8.0F, 90.0F}, .scattered = {40.0F, 130.0F, 30.0F}},
    {.swallowed = {25.0F, 60.0F, 140.0F}, .scattered = {200.0F, 150.0F, 90.0F}},
    {.swallowed = {8.0F, 250.0F, 250.0F}, .scattered = {160.0F, 15.0F, 15.0F}},
    {.swallowed = {30.0F, 200.0F, 12.0F}, .scattered = {110.0F, 20.0F, 170.0F}},
    {.swallowed = {1.0F, 1.0F, 1.0F}, .scattered = {400.0F, 400.0F, 400.0F}},
    {.swallowed = {400.0F, 400.0F, 400.0F}, .scattered = {1.0F, 1.0F, 1.0F}},
};
constexpr int32_t ownChoice = count(colors) + 1;
static_assert(count(colorNames) == ownChoice + 2, "one name for each, and Natural");

/* Water that throws back as much of each channel as the color has of it. */
WaterColor waterOf(uint32_t shown) {
    constexpr float thickness = 200.0F; /* so that little of the ground is seen */
    constexpr float least = 1.0F;
    const auto [red, green, blue] = channelsOf(shown);
    const auto scatter = [](uint8_t channel) { return least + (thickness * static_cast<float>(channel) / 255.0F); };
    const auto swallow = [](uint8_t channel) {
        return least + (thickness * static_cast<float>(255 - channel) / 255.0F);
    };
    return {
        .swallowed = {swallow(red), swallow(green), swallow(blue)},
        .scattered = {scatter(red), scatter(green), scatter(blue)},
    };
}

/* About how it looks: the part of the light that comes back out of deep water. Clear water has no color of its own. */
uint32_t waterSample(const Item & /*item*/) {
    constexpr int32_t clear = 1;
    if (color == ownChoice) {
        return ownColor;
    }
    if (color <= clear) {
        return noColor;
    }
    const auto &[swallowed, scattered] = colors[color - 1];
    const auto partOf = [&](int32_t i) { return scattered[i] / (scattered[i] + swallowed[i]); };
    return rgbOf(partOf(0), partOf(1), partOf(2));
}

BorrowedChange colorChange(0x45c49d82, 8);

/* In the picture, the numbers of the water follow each other. */
PictureChange::Number waterNumber(int32_t place, float value) {
    return {.id = static_cast<uint32_t>(menu::values::pictureWater.get() + place), .value = value, .unknown = 0.0F};
}

void showColor(const WaterColor &water) {
    const float *const scattered = water.scattered;
    const float *const swallowed = water.swallowed;
    colorChange.show({
        waterNumber(0, 1.0F),
        waterNumber(1, scattered[0]),
        waterNumber(2, scattered[1]),
        waterNumber(3, scattered[2]),
        waterNumber(4, swallowed[0]),
        waterNumber(5, swallowed[1]),
        waterNumber(6, swallowed[2]),
    });
}

/* --- The height ------------------------------------------------------------------------------ */

int32_t height;
constexpr IntRange heightRange = {.min = -30, .max = 60, .step = 1, .initial = 0};

constexpr int32_t unknown = INT32_MIN; /* the menu may have been loaded before */
int32_t appliedHeight;

/* It is the game's own way, and it goes for swimming and boats too. Dry land has no water to rise, so it only floods
 * where the water of the map goes on under the ground. */
void keepHeight() {
    constexpr uint32_t applyFrames = 60;
    const bool isTime = height != 0 && frameNumber() % applyFrames == 0;
    if ((height != appliedHeight || isTime) && menu::natives::waterHeight.isKnown()) {
        menu::natives::waterHeight.call(static_cast<float>(height));
        appliedHeight = height;
    }
}

/* --- The force field ------------------------------------------------------------------------- */

bool forceField;
int32_t fieldSize;
constexpr IntRange fieldRange = {.min = 8, .max = 40, .step = 2, .initial = 20};

using menu::abi::WaterPush;

/* Each push counts for one frame. */
void pushWaterAway() {
    constexpr float reachPerSpread = 4.0F; /* from one side to the other */
    constexpr float almostToTheGround = -0.95F;
    auto *const push = menu::addresses::waterPush.function<void(const WaterPush *request)>();
    const Player player = Player::current();
    if (!forceField || !push || !player) { /* without a player there may be no water yet */
        return;
    }
    const Vec3 middle = player.position();
    const WaterPush request = {
        .position = {middle.x, middle.y, middle.z},
        .spread = static_cast<float>(fieldSize) / reachPerSpread,
        .strength = almostToTheGround,
    };
    push(&request);
}

/* --- The page -------------------------------------------------------------------------------- */

void init() {
    appliedHeight = unknown;
    colorChange.reset();
    for (ShownChange &each : waveChanges) {
        each.reset();
    }
}

void frame() {
    keepHeight();
    pushWaterAway();
    if (!areKnown(needs<borrowedChangeNeeds, menu::values::pictureWater>)) {
        return;
    }
    for (int32_t i = 0; i < count(waveChanges); i++) {
        waveChanges[i].update(waves == i + 1);
    }
    if (color != 0) {
        showColor(color == ownChoice ? waterOf(ownColor) : colors[color - 1]);
    } else {
        colorChange.hide(waterNumber(0, 0.0F));
    }
}

constexpr Setting settings[] = {
    {"waves", waves, waveNames, 0},
    {"water_color", color, colorNames, 0},
    {"water_own_color", ownColor, 0x00A0C8},
    {"water_level", height, heightRange},
    {"water_field_size", fieldSize, fieldRange},
};

constexpr const OffsetId *waterNeeds = needs<borrowedChangeNeeds, menu::values::pictureWater>;

constexpr Item items[] = {
    Choice("Waves", waves, waveNames).needs(waterNeeds).about("How high the waves are"),
    Choice("Water colour", color, colorNames).color(waterSample).needs(waterNeeds).about("How the water looks"),
    ColorPicker("Own water colour", ownColor)
        .partOf([] { return color == ownChoice; })
        .needs(waterNeeds)
        .about("In the sun and from above it may look a little different"),
    Number("Water level", height, heightRange, " m")
        .shows(firstIs<"Normal">)
        .needs(needs<menu::natives::waterHeight>)
        .about("Raises or lowers the water, also for boats; dry land is often not flooded"),
    Toggle("Water force field", forceField)
        .needs(needs<menu::addresses::waterPush>)
        .about("The water moves away from you, down to the ground"),
    Number("Force field size", fieldSize, fieldRange, " m")
        .partOf(forceField)
        .needs(needs<menu::addresses::waterPush>)
        .about("How far around you the water moves away"),
};

} // namespace

const Feature waterFeature = {.settings = settings, .init = init, .frame = frame};

const Page waterPage = {.title = "Water", .items = items};
