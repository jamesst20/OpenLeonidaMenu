#include "common/picture_change.hpp"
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

constexpr const char *colorNames[] = {
    "Natural", "Crystal clear", "Turquoise", "Deep blue", "Green", "Muddy", "Red", "Purple", "Milky", "Black", nullptr,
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
static_assert(count(colorNames) == count(colors) + 2, "one name for each, and Natural");

/* None of the changes sets only the color of the water, so one of them gets other numbers meanwhile. */
class BorrowedChange {
  public:
    static constexpr uint32_t name = 0x45c49d82;

    /* Returns false when it is not as expected. */
    static bool put(const WaterColor &water) {
        PictureChange::Number *const numbers = find();
        if (!numbers) {
            return false;
        }
        if (numbers[0].id != useColor()) {
            keep(numbers);
        }
        put(numbers[0], useColor(), 1.0F);
        for (int32_t i = 0; i < 3; i++) {
            put(numbers[1 + i], firstScattered() + i, water.scattered[i]);
            put(numbers[4 + i], firstSwallowed() + i, water.swallowed[i]);
        }
        put(numbers[7], useColor(), 1.0F);
        return true;
    }

    /* After the menu was loaded again, its own numbers are not known any more. Then it does nothing instead. */
    static void giveBack() {
        PictureChange::Number *const numbers = find();
        if (!numbers || numbers[0].id != useColor()) {
            return;
        }
        for (int32_t i = 0; i < size; i++) {
            const PictureChange::Number nothing = {.id = useColor(), .value = 0.0F, .unknown = 0.0F};
            write(numbers[i], isKept_ ? kept_[i] : nothing);
        }
        isKept_ = false;
    }

  private:
    static constexpr int32_t size = 8;

    /* Numbers of the picture. */
    static uint32_t useColor() { return static_cast<uint32_t>(menu::values::pictureWater.get()); }
    static uint32_t firstScattered() { return useColor() + 1; }
    static uint32_t firstSwallowed() { return useColor() + 4; }

    static PictureChange::Number *find() {
        const PictureChange *const change = findPictureChange(name);
        return change && change->count == size ? change->numbers : nullptr;
    }

    static void keep(const PictureChange::Number *numbers) {
        isKept_ = memory::readBytes(reinterpret_cast<uintptr_t>(numbers), kept_, sizeof kept_);
    }

    static void write(PictureChange::Number &number, const PictureChange::Number &value) {
        memory::write<PictureChange::Number>(reinterpret_cast<uintptr_t>(&number), value);
    }

    static void put(PictureChange::Number &number, uint32_t id, float value) {
        write(number, {.id = id, .value = value, .unknown = 0.0F});
    }

    static inline PictureChange::Number kept_[size];
    static inline bool isKept_ = false;
};

ShownChange colorChange(BorrowedChange::name);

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
    if (!areKnown(needs<shownChangeNeeds, menu::addresses::pictureChanges, menu::values::pictureWater>)) {
        return;
    }
    for (int32_t i = 0; i < count(waveChanges); i++) {
        waveChanges[i].update(waves == i + 1);
    }
    colorChange.update(color != 0 && BorrowedChange::put(colors[color - 1]));
    if (color == 0) {
        BorrowedChange::giveBack();
    }
}

constexpr Setting settings[] = {
    {"waves", waves, waveNames, 0},
    {"water_color", color, colorNames, 0},
    {"water_level", height, heightRange},
};

constexpr const OffsetId *waterNeeds =
    needs<shownChangeNeeds, menu::addresses::pictureChanges, menu::values::pictureWater>;

constexpr Item items[] = {
    Choice("Waves", waves, waveNames).needs(waterNeeds),
    Choice("Water colour", color, colorNames).needs(waterNeeds),
    Number("Water level", height, heightRange, " m").needs(needs<menu::natives::waterHeight>),
};

} // namespace

const Feature waterFeature = {.settings = settings, .init = init, .frame = frame};

const Page waterPage = {.title = "Water Menu", .items = items};
