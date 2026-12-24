#include "misc/colours.hpp"

#include "common/picture_change.hpp"

using namespace ol;

namespace {

constexpr IntRange percentRange = {.min = 0, .max = 200, .step = 5, .initial = 100};

int32_t red;
int32_t green;
int32_t blue;
int32_t look;

/* How much there is of each, 1 for as it is. */
struct Colours {
    float red = 1.0F;
    float green = 1.0F;
    float blue = 1.0F;
    float saturation = 1.0F;

    friend constexpr bool operator==(const Colours &, const Colours &) = default;
};

constexpr const char *lookNames[] = {
    "Off", "Black and white", "Sepia", "Golden", "Cold", "Faded", "Vivid", "Neon", "Toxic", nullptr,
};
constexpr Colours looks[] = {
    {},
    {.saturation = 0.0F},
    {.red = 1.15F, .green = 0.95F, .blue = 0.65F, .saturation = 0.0F},
    {.red = 1.15F, .green = 1.0F, .blue = 0.75F, .saturation = 1.1F},
    {.red = 0.8F, .green = 0.95F, .blue = 1.2F, .saturation = 0.9F},
    {.saturation = 0.45F},
    {.saturation = 1.5F},
    {.red = 1.2F, .green = 0.85F, .blue = 1.25F, .saturation = 1.5F},
    {.red = 0.8F, .green = 1.2F, .blue = 0.65F, .saturation = 0.8F},
};
static_assert(count(lookNames) == count(looks) + 1, "one name for each look");

/* A change that the game never shows. It gets the numbers for the colours while there is something to change. */
class ColourChange {
  public:
    /* It may still have them from when the menu was loaded before. */
    void reset() {
        change_.reset();
        isBorrowed_ = true;
    }

    void update(const Colours &wanted) {
        const bool isOn = wanted != Colours{};
        if (isOn) {
            isBorrowed_ = borrow(wanted);
        } else if (isBorrowed_) {
            giveBack();
        }
        change_.update(isOn && isBorrowed_);
        isBorrowed_ = isOn && isBorrowed_;
    }

  private:
    using Number = PictureChange::Number;

    static constexpr uint32_t name = 0xf2bd9102;
    static constexpr float ownValues[] = {1.0F, 0.0F, 0.0F, 0.0F, 0.032F, 0.0F, 1.0F, 0.0F, 0.0F};

    static bool borrow(const Colours &wanted) {
        const auto first = static_cast<uint32_t>(menu::values::pictureColors.get());
        const Number numbers[] = {
            {.id = first, .value = 1.0F, .unknown = 1.0F},
            {.id = first + 0x10, .value = wanted.red, .unknown = 0.0F},
            {.id = first + 0x11, .value = wanted.green, .unknown = 0.0F},
            {.id = first + 0x12, .value = wanted.blue, .unknown = 0.0F},
            {.id = first + 0x13, .value = wanted.saturation, .unknown = 0.0F},
        };
        /* The saturation comes last, and is left to the slider for it unless a look has its own. */
        return write({numbers, count(numbers) - (wanted.saturation == 1.0F ? 1 : 0)});
    }

    static void giveBack() {
        Number numbers[count(ownValues)];
        for (int32_t i = 0; i < count(ownValues); i++) {
            numbers[i] = {
                .id = static_cast<uint32_t>(menu::values::pictureWarp.get() + i),
                .value = ownValues[i],
                .unknown = 1.0F,
            };
        }
        write(numbers);
    }

    /* Returns false when the change is not the one it should be. */
    static bool write(List<const Number> numbers) {
        const PictureChange *const change = findPictureChange(name);
        if (!change || change->capacity != count(ownValues)) {
            return false;
        }
        for (int32_t i = 0; i < numbers.size(); i++) {
            memory::write<Number>(reinterpret_cast<uintptr_t>(change->numbers + i), numbers[i]);
        }
        return memory::write<uint32_t>(reinterpret_cast<uintptr_t>(&change->count), numbers.size());
    }

    ShownChange change_ = ShownChange(name);
    bool isBorrowed_ = false;
};

ColourChange change;

constexpr auto colourNeeds =
    listOf<shownChangeNeeds, menu::addresses::pictureChanges, menu::values::pictureColors, menu::values::pictureWarp>;

float partOf(int32_t percent) {
    return static_cast<float>(percent) / 100.0F;
}

void frame() {
    if (!areKnown(needs<colourNeeds>)) {
        return;
    }
    Colours wanted = looks[look];
    wanted.red *= partOf(red);
    wanted.green *= partOf(green);
    wanted.blue *= partOf(blue);
    change.update(wanted);
}

void reset() {
    look = 0;
    red = green = blue = percentRange.initial;
}

constexpr Setting settings[] = {
    {"colour_look", look, lookNames, 0},
    {"colour_red", red, percentRange},
    {"colour_green", green, percentRange},
    {"colour_blue", blue, percentRange},
};

constexpr Item items[] = {
    Action("Reset colours", reset),
    Choice("Look", look, lookNames).needs(needs<colourNeeds>),
    Number("Red", red, percentRange, "%").needs(needs<colourNeeds>),
    Number("Green", green, percentRange, "%").needs(needs<colourNeeds>),
    Number("Blue", blue, percentRange, "%").needs(needs<colourNeeds>),
};

} // namespace

const Feature coloursFeature = {.settings = settings, .init = [] { change.reset(); }, .frame = frame};

const Page coloursPage = {.title = "Colours", .items = items};
