#include "misc/colours.hpp"

#include "common/lowest_is.hpp"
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

/* Only the screen for calibrating the TV needs this one. The game keeps writing to some of the others. */
BorrowedChange change(0x4d613fa2, 7);

constexpr auto colourNeeds = listOf<borrowedChangeNeeds, menu::values::pictureColors>;

PictureChange::Number numberAt(int32_t place, float value) {
    return {
        .id = static_cast<uint32_t>(menu::values::pictureColors.get() + place),
        .value = value,
        .unknown = place == 0 ? 1.0F : 0.0F,
    };
}

void show(const Colours &colours) {
    const PictureChange::Number isUsed = numberAt(0, 1.0F);
    change.show({
        isUsed,
        numberAt(0x8, colours.red),
        numberAt(0x9, colours.green),
        numberAt(0xa, colours.blue),
        /* This is left to its own slider unless a look changes it. */
        colours.saturation == 1.0F ? isUsed : numberAt(0x13, colours.saturation),
    });
}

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
    if (wanted != Colours{}) {
        show(wanted);
    } else {
        change.hide(numberAt(0, 0.0F));
    }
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
    Action("Reset colours", reset).about("The picture has its normal colours again"),
    Choice("Look", look, lookNames).needs(needs<colourNeeds>).about("The three rows below change it further"),
    Number("Red", red, percentRange, "%")
        .shows(percentOfNormal)
        .needs(needs<colourNeeds>)
        .about("How much red the picture has; 100% is normal"),
    Number("Green", green, percentRange, "%")
        .shows(percentOfNormal)
        .needs(needs<colourNeeds>)
        .about("How much green the picture has; 100% is normal"),
    Number("Blue", blue, percentRange, "%")
        .shows(percentOfNormal)
        .needs(needs<colourNeeds>)
        .about("How much blue the picture has; 100% is normal"),
};

} // namespace

const Feature coloursFeature = {.settings = settings, .init = [] { change.reset(); }, .frame = frame};

const Page coloursPage = {.title = "Colours", .items = items};
