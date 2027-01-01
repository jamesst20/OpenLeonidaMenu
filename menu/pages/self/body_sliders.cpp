#include "self/body_sliders.hpp"

#include "common/shapes.hpp"
#include "self/borrowed_look.hpp"

using namespace ol;

namespace {

enum class Tissue : uint8_t { Other, Fat, Muscle };

struct SliderShapes {
    BodySlider slider;
    Tissue tissue;
    uint32_t more;
    uint32_t less; /* `none` when `more` can go below its normal value */
};

constexpr uint32_t none = 0;

// NOLINTBEGIN(modernize-use-designated-initializers): a table in the order of SliderShapes
constexpr SliderShapes sliderShapes[] = {
    {BodySlider::ChestFat, Tissue::Fat, 0xfbc18785, 0x47164eb7},
    {BodySlider::ChestMuscle, Tissue::Muscle, 0xf8ca1901, none},
    {BodySlider::BreastSize, Tissue::Other, 0x377b0101, 0x48f90678},
    {BodySlider::BreastHeight, Tissue::Other, 0xf9bc636e, 0x12b6dd5f},
    {BodySlider::BreastSpacing, Tissue::Other, 0xb3e7142f, 0x36c800c8},
    {BodySlider::BreastRoundness, Tissue::Other, 0x8a7d0c78, 0xb2efcb7f},
    {BodySlider::Cleavage, Tissue::Other, 0xf9dc7b4c, 0xc7717edf},
    {BodySlider::ChestHeight, Tissue::Other, 0xa064c82b, 0x9b89a2b0},
    {BodySlider::BellyFat, Tissue::Fat, 0xefc858c0, 0x74a5940e},
    {BodySlider::BellyMuscle, Tissue::Muscle, 0x860a629a, none},
    {BodySlider::BellyRoundness, Tissue::Other, 0xa1aede2a, none},
    {BodySlider::LoveHandles, Tissue::Fat, 0xb0c81e7f, 0x9ffec641},
    {BodySlider::LoveHandlesMuscle, Tissue::Muscle, 0x3f088cd7, none},
    {BodySlider::HipFat, Tissue::Fat, 0x0978bf99, 0x596b89f1},
    {BodySlider::HipMuscle, Tissue::Muscle, 0xfc1aaed3, none},
    {BodySlider::HipWidth, Tissue::Other, 0x6c83d62b, none},
    {BodySlider::HipHeight, Tissue::Other, 0xa64a2b22, 0xee16a69c},
    {BodySlider::ButtFat, Tissue::Fat, 0xb65f7951, 0x1d70bfc2},
    {BodySlider::ButtMuscle, Tissue::Muscle, 0x2267feeb, none},
    {BodySlider::ButtSize, Tissue::Other, 0x5a502ae2, none},
    {BodySlider::ThighFat, Tissue::Fat, 0x525a6395, 0x7636ca63},
    {BodySlider::ThighMuscle, Tissue::Muscle, 0x9e37dc2e, none},
    {BodySlider::CalfFat, Tissue::Fat, 0x4c92b04a, 0xb3925c52},
    {BodySlider::CalfMuscle, Tissue::Muscle, 0x798aa11f, none},
    {BodySlider::ShoulderFat, Tissue::Fat, 0x6d8264ca, 0xfb039566},
    {BodySlider::ShoulderMuscle, Tissue::Muscle, 0xab82da7b, none},
    {BodySlider::UpperArmFat, Tissue::Fat, 0xc8a41369, 0x5a7029e5},
    {BodySlider::UpperArmMuscle, Tissue::Muscle, 0x37657a6b, none},
    {BodySlider::Biceps, Tissue::Muscle, 0xc0fd5915, none},
    {BodySlider::Triceps, Tissue::Muscle, 0xa981e727, none},
    {BodySlider::ForearmFat, Tissue::Fat, 0x7e5f130b, 0x49c5ac98},
    {BodySlider::ForearmMuscle, Tissue::Muscle, 0x33c4e1ea, none},
    {BodySlider::BackFat, Tissue::Fat, 0x722b3991, 0xe79422cf},
    {BodySlider::BackMuscle, Tissue::Muscle, 0x083e8443, none},
    {BodySlider::NeckFat, Tissue::Fat, 0x334633c1, 0xefc4dbff},
    {BodySlider::NeckMuscle, Tissue::Muscle, 0x97d111cf, none},
};
// NOLINTEND(modernize-use-designated-initializers)

constexpr bool isInOrder() {
    for (int32_t i = 0; i < count(sliderShapes); i++) {
        if (static_cast<int32_t>(sliderShapes[i].slider) != i) {
            return false;
        }
    }
    return count(sliderShapes) == bodySliderCount;
}
static_assert(isInOrder(), "one row for each slider");

/* A value of the body that the menu adds to. */
class ChangedValue {
  public:
    [[nodiscard]] bool isChanged() const { return isChanged_; }

    /* What it is without the change. The game may have put back a normal value, which can be another than before. */
    [[nodiscard]] float normal(float now) const {
        constexpr float same = 0.001F;
        return isChanged_ && __builtin_fabsf(now - written_) <= same ? normal_ : now;
    }

    /* Returns what to write. */
    float change(float now, float amount) {
        constexpr float lowest = -0.5F;
        constexpr float highest = 1.5F;
        normal_ = normal(now);
        isChanged_ = amount != 0.0F;
        written_ = isChanged_ ? clamp(normal_ + amount, lowest, highest) : normal_;
        return written_;
    }

  private:
    float normal_ = 0.0F;
    float written_ = 0.0F;
    bool isChanged_ = false;
};

/* The body of one character. */
class Body {
  public:
    [[nodiscard]] const BodyChanges &changes() const { return changes_; }
    void setChanges(const BodyChanges &changes) { changes_ = changes; }

    void apply(const Player &player) {
        applySize(player.object());
        const BodyShapes shapes(player);
        if (!shapes) {
            return;
        }
        for (const SliderShapes &slider : sliderShapes) {
            const float amount = amountOf(slider);
            ChangedValue(&values)[2] = values_[static_cast<int32_t>(slider.slider)];
            if (slider.less == none) {
                applyShape(shapes, slider.more, values[0], amount);
            } else {
                applyShape(shapes, slider.more, values[0], amount > 0.0F ? amount : 0.0F);
                applyShape(shapes, slider.less, values[1], amount < 0.0F ? -amount : 0.0F);
            }
        }
    }

    void clear(const Player &player) {
        const BodyShapes shapes(player);
        if (!shapes) {
            return;
        }
        for (const SliderShapes &slider : sliderShapes) {
            ChangedValue(&values)[2] = values_[static_cast<int32_t>(slider.slider)];
            clearShape(shapes, slider.more, values[0]);
            if (slider.less != none) {
                clearShape(shapes, slider.less, values[1]);
            }
        }
    }

  private:
    [[nodiscard]] float amountOf(const SliderShapes &slider) {
        int32_t percent = changes_[slider.slider];
        if (slider.tissue == Tissue::Fat) {
            percent += changes_.fat;
        } else if (slider.tissue == Tissue::Muscle) {
            percent += changes_.muscle;
        }
        return static_cast<float>(percent) / 100.0F;
    }

    static void applyShape(const BodyShapes &shapes, uint32_t name, ChangedValue &value, float amount) {
        float now = 0.0F;
        if ((!value.isChanged() && amount == 0.0F) || !shapes.get(name, now)) {
            return;
        }
        const float next = value.change(now, amount);
        if (next != now) {
            shapes.set(name, next);
        }
    }

    static void clearShape(const BodyShapes &shapes, uint32_t name, ChangedValue &value) {
        float now = 0.0F;
        if (shapes.get(name, now) && now != 0.0F) {
            shapes.set(name, 0.0F);
        }
        value = {};
    }

    /* The length of the object's own axes, next to the two that are not its right side. The game keeps what is added
     * to the normal size. */
    void applySize(uintptr_t object) {
        constexpr uintptr_t objectSize = 0x5c;
        constexpr uintptr_t objectHeight = 0x6c;
        constexpr float normalPercent = 100.0F;
        const float part = static_cast<float>(changes_.size) / normalPercent;
        const float borrowed = borrowedHeight();
        const uintptr_t addresses[] = {object + objectSize, object + objectHeight};
        for (int32_t i = 0; i < count(addresses); i++) {
            if (!sizes_[i].isChanged() && part == 1.0F && borrowed == 0.0F) {
                continue;
            }
            const auto now = memory::read<float>(addresses[i]);
            const float own = 1.0F + sizes_[i].normal(now);
            const float next = sizes_[i].change(now, ((borrowed != 0.0F ? borrowed : own) * part) - own);
            if (next != now) {
                memory::write<float>(addresses[i], next);
            }
        }
    }

    BodyChanges changes_;
    ChangedValue values_[bodySliderCount][2];
    ChangedValue sizes_[2];
};

Body bodies[characterCount];
Body *shown; /* the one that bodyNow is about */

void reset() {
    for (Body &body : bodies) {
        body = {};
    }
    bodyNow = {};
    shown = nullptr;
}

void frame() {
    const int32_t character = playerCharacter();
    if (character == noCharacter) {
        return;
    }
    Body *const body = &bodies[character];
    if (shown != body) {
        bodyNow = body->changes();
        shown = body;
    }
    body->setChanges(bodyNow);
    body->apply(Player::current());
}

} // namespace

BodyChanges bodyNow;

int32_t characterOf(uint64_t model) {
    constexpr uint64_t models[characterCount] = {0x6b13b6b43f959856, 0xfbf1dae41545b75d};
    for (int32_t i = 0; i < characterCount; i++) {
        if (models[i] == model) {
            return i;
        }
    }
    return noCharacter;
}

int32_t playerCharacter() {
    const Player player = Player::current();
    return player ? characterOf(player.model()) : noCharacter;
}

void clearBodyShape() {
    if (const int32_t character = playerCharacter(); character != noCharacter) {
        bodies[character].clear(Player::current());
    }
}

const Feature bodySlidersFeature = {.init = reset, .frame = frame};
