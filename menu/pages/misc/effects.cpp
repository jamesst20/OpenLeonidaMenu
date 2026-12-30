#include "common/lowest_is.hpp"
#include "misc/colours.hpp"
#include "misc/misc.hpp"

using namespace ol;

namespace {

constexpr IntRange fromMiddle = {.min = -100, .max = 100, .step = 2, .initial = 0};
constexpr IntRange fromHalf = {.min = 0, .max = 100, .step = 1, .initial = 50};
constexpr IntRange fromZero = {.min = 0, .max = 100, .step = 1, .initial = 0};

/* One slider of the game's photo editor, for the picture of the game itself. */
class PictureEffect {
  public:
    constexpr PictureEffect(uint32_t name, const IntRange &range) : range_(range), name_(name), shown_(range.initial) {}

    /* For its slider on the page. */
    constexpr int32_t &wanted() { return wanted_; }

    void reset() { wanted_ = range_.initial; }

    void update() {
        constexpr uint32_t checkFrames = 30;
        const int32_t normal = range_.initial;
        if (shown_ != normal && frameNumber() % checkFrames == 0 && !isOn()) {
            shown_ = normal;
        }
        if (wanted_ == shown_) {
            return;
        }
        if (wanted_ == normal) {
            menu::natives::pictureEffectStop.call(name_);
        } else {
            if (shown_ == normal) {
                menu::natives::pictureEffectStart.call(name_);
            }
            setStrength(wanted_);
        }
        shown_ = wanted_;
    }

    void forgetShown() { shown_ = range_.initial; }

  private:
    [[nodiscard]] bool isOn() const { return menu::natives::pictureEffectOn.call<bool>(name_); }

    /* An effect with two directions has one strength for each of them. */
    void setStrength(int32_t value) const {
        if (range_.initial == range_.min) {
            menu::natives::pictureEffectStrength.call(name_, static_cast<float>(value) / 100.0F);
        } else {
            setSide(0, range_.initial - value, range_.initial - range_.min);
            setSide(1, value - range_.initial, range_.max - range_.initial);
        }
    }

    void setSide(int32_t side, int32_t amount, int32_t most) const {
        const float strength = amount > 0 ? static_cast<float>(amount) / static_cast<float>(most) : 0.0F;
        menu::natives::pictureEffectSide.call(name_, side, strength);
    }

    const IntRange &range_;
    uint32_t name_;
    int32_t shown_;
    int32_t wanted_ = 0;
};

PictureEffect exposure(0x21503bc7, fromMiddle);
PictureEffect contrast(0x71e83fea, fromMiddle);
PictureEffect highlights(0x344e6782, fromMiddle);
PictureEffect shadows(0xd5765b94, fromHalf);
PictureEffect saturation(0x2ba93730, fromHalf);
PictureEffect sharpness(0x0970d4e7, fromZero);
PictureEffect grain(0xd1f4b132, fromZero);
PictureEffect temperature(0xcc6151cd, fromMiddle);
PictureEffect tint(0xf7945daf, fromMiddle);
PictureEffect gamma(0x6fbf7afc, fromHalf);
PictureEffect lensFlare(0x70daf639, fromHalf);
PictureEffect bloom(0x266e317b, fromHalf);
PictureEffect aberration(0x82ae3e2f, fromZero);

constexpr PictureEffect *effects[] = {
    &exposure,    &contrast, &highlights, &shadows,   &saturation, &sharpness,  &grain,
    &temperature, &tint,     &gamma,      &lensFlare, &bloom,      &aberration,
};

void frame() {
    for (PictureEffect *effect : effects) {
        effect->update();
    }
}

void reset() {
    for (PictureEffect *effect : effects) {
        effect->reset();
    }
}

void init() {
    for (PictureEffect *effect : effects) {
        effect->forgetShown();
    }
}

constexpr Setting saved(const char *key, PictureEffect &effect, const IntRange &range) {
    return {key, effect.wanted(), range};
}

constexpr Setting settings[] = {
    saved("effect_exposure", exposure, fromMiddle),
    saved("effect_contrast", contrast, fromMiddle),
    saved("effect_highlights", highlights, fromMiddle),
    saved("effect_shadows", shadows, fromHalf),
    saved("effect_saturation", saturation, fromHalf),
    saved("effect_sharpness", sharpness, fromZero),
    saved("effect_grain", grain, fromZero),
    saved("effect_temperature", temperature, fromMiddle),
    saved("effect_tint", tint, fromMiddle),
    saved("effect_gamma", gamma, fromHalf),
    saved("effect_lens_flare", lensFlare, fromHalf),
    saved("effect_bloom", bloom, fromHalf),
    saved("effect_aberration", aberration, fromZero),
};

constexpr const OffsetId *pictureNeeds =
    needs<menu::natives::pictureEffectOn, menu::natives::pictureEffectStart, menu::natives::pictureEffectStop,
          menu::natives::pictureEffectSide, menu::natives::pictureEffectStrength>;

constexpr Item slider(const char *label, PictureEffect &effect, const IntRange &range) {
    return Number(label, effect.wanted(), range)
        .shows(range.initial == range.min ? lowestIs<"Off"> : firstIs<"Normal">)
        .needs(pictureNeeds);
}

constexpr Item pictureItems[] = {
    Action("Reset the picture", reset).needs(pictureNeeds).about("Every slider below is normal again"),
    slider("Exposure", exposure, fromMiddle).about("How bright the picture is"),
    slider("Contrast", contrast, fromMiddle).about("The difference between bright and dark"),
    slider("Highlights", highlights, fromMiddle).about("The bright parts of the picture"),
    slider("Shadows", shadows, fromHalf).about("The dark parts of the picture"),
    slider("Saturation", saturation, fromHalf).about("How strong the colours are"),
    slider("Sharpness", sharpness, fromZero).about("Makes edges clearer"),
    slider("Grain", grain, fromZero).about("Small dots, as in an old film"),
    slider("Temperature", temperature, fromMiddle).about("From cold and blue to warm and orange"),
    slider("Tint", tint, fromMiddle).about("From green to pink"),
    slider("Gamma", gamma, fromHalf).about("How bright what is between bright and dark is"),
    slider("Lens flare", lensFlare, fromHalf).about("Spots of light when you look at the sun or a lamp"),
    slider("Bloom", bloom, fromHalf).about("How much bright things glow"),
    slider("Coloured edges", aberration, fromZero)
        .foundBy("chromatic aberration")
        .about("Things have a line of colour around them, as in a cheap camera"),
};

} // namespace

const Feature effectsFeature = {.settings = settings, .init = init, .frame = frame};

const Rows pictureRows = pictureItems;
