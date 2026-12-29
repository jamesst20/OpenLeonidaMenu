#include "animations/clip.hpp"

using namespace ol;

namespace {

/* What the game takes for one animation. Zero is the normal value of the unknown parts. */
struct alignas(16) Animation {
    uint64_t unknown1;
    uint32_t file;
    uint32_t clip;
    uint32_t unknown2;
    float speed;
    float weight;
    uint32_t unknown3;
    float blendIn; /* seconds */
    float blendOut;
    int32_t length; /* -1 for the whole clip */
    uint32_t unknown4[3];
    uint64_t flags;
    uint64_t unknown5[2];
    float blendEnd;
    uint32_t unknown6[17];
};

static_assert(offsetof(Animation, file) == 0x08, "animations must match the game");
static_assert(offsetof(Animation, blendIn) == 0x20, "animations must match the game");
static_assert(offsetof(Animation, flags) == 0x38, "animations must match the game");
static_assert(offsetof(Animation, blendEnd) == 0x50, "animations must match the game");

} // namespace

void Clip::play(const Person &person, float blendSeconds, bool loop) const {
    constexpr int32_t wholeClip = -1;
    constexpr uint64_t repeat = 1;
    const Animation animation = {
        .file = file,
        .clip = name,
        .speed = 1.0F,
        .weight = 1.0F,
        .blendIn = blendSeconds,
        .blendOut = blendSeconds,
        .length = wholeClip,
        .flags = loop ? repeat : 0,
        .blendEnd = blendSeconds,
    };
    menu::natives::pedAnimate.call(person, &animation);
}

float Clip::progress(const Person &person) const {
    return menu::natives::animationProgress.call<float>(person, file, name);
}

void ClipLoader::load(const Clip &clip) {
    wanted_ = clip;
    askedAt_ = frameNumber();
}

void ClipLoader::update() {
    constexpr uint32_t mostFrames = 300;
    if (!wanted_) {
        return;
    }
    if ((menu::natives::animationLoaded.call<uint32_t>(wanted_.file) & 1U) != 0) {
        wanted_ = {};
        ready_();
    } else if (frameNumber() - askedAt_ > mostFrames) {
        wanted_ = {};
        showProblem("The animation did not load.");
    } else {
        menu::natives::animationLoad.call(wanted_.file);
    }
}
