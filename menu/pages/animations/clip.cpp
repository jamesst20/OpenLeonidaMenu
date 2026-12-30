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
    uint32_t unknown4[2];
    uint32_t anchorMode; /* 1 when anchored with flag 0x10 */
    uint64_t flags;
    uint64_t unknown5[2];
    float blendEnd;
    uint32_t unknown6;
    float anchorX;
    float anchorY;
    float anchorZ;
    uint32_t unknown7[3];
    float anchorYaw;
    uint32_t unknown8[9];
};

static_assert(offsetof(Animation, file) == 0x08, "animations must match the game");
static_assert(offsetof(Animation, blendIn) == 0x20, "animations must match the game");
static_assert(offsetof(Animation, anchorMode) == 0x34, "animations must match the game");
static_assert(offsetof(Animation, flags) == 0x38, "animations must match the game");
static_assert(offsetof(Animation, blendEnd) == 0x50, "animations must match the game");
static_assert(offsetof(Animation, anchorX) == 0x58, "animations must match the game");
static_assert(offsetof(Animation, anchorZ) == 0x60, "animations must match the game");
static_assert(offsetof(Animation, anchorYaw) == 0x70, "animations must match the game");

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

void Clip::playSynced(const Person &person, const Vec3 &anchor, float yawRadians, float blendSeconds, bool loop) const {
    constexpr int32_t wholeClip = -1;
    constexpr uint64_t repeat = 1;
    constexpr uint64_t anchored = 16;
    const Animation animation = {
        .file = file,
        .clip = name,
        .speed = 1.0F,
        .weight = 1.0F,
        .blendIn = blendSeconds,
        .blendOut = blendSeconds,
        .length = wholeClip,
        .anchorMode = 1,
        .flags = (loop ? repeat : 0ULL) | anchored,
        .blendEnd = blendSeconds,
        .anchorX = anchor.x,
        .anchorY = anchor.y,
        .anchorZ = anchor.z,
        .anchorYaw = yawRadians,
    };
    menu::natives::pedAnimate.call(person, &animation);
}

void Clip::playAnchored(const Person &person, const Vec3 &anchor, float yawRadians, float blendIn,
                        bool hasNextStage) const {
    constexpr int32_t wholeClip = -1;
    constexpr float blendOut = 0.25F;
    constexpr uint64_t anchoredFlags = 0x0004000000000904ULL;
    constexpr uint64_t holdForNext = 0x2ULL;
    const Animation animation = {
        .file = file,
        .clip = name,
        .speed = 1.0F,
        .weight = 1.0F,
        .blendIn = blendIn,
        .blendOut = blendOut,
        .length = wholeClip,
        .flags = hasNextStage ? (anchoredFlags | holdForNext) : anchoredFlags,
        .blendEnd = blendOut,
        .anchorX = anchor.x,
        .anchorY = anchor.y,
        .anchorZ = anchor.z,
        .anchorYaw = yawRadians,
    };
    menu::natives::pedAnimate.call(person, &animation);
}

float Clip::progress(const Person &person) const {
    return menu::natives::animationProgress.call<float>(person, file, name);
}

void ClipLoader::load(const Clip &clip) {
    wanted_ = clip;
    second_ = {};
    askedAt_ = frameNumber();
}

void ClipLoader::loadPair(const Clip &first, const Clip &second) {
    wanted_ = first;
    second_ = second;
    askedAt_ = frameNumber();
}

void ClipLoader::update() {
    constexpr uint32_t mostFrames = 300;
    if (!wanted_) {
        return;
    }
    const bool firstReady = (menu::natives::animationLoaded.call<uint32_t>(wanted_.file) & 1U) != 0;
    const bool hasSecond = second_ && second_.file != wanted_.file;
    const bool secondReady = !hasSecond || (menu::natives::animationLoaded.call<uint32_t>(second_.file) & 1U) != 0;
    if (firstReady && secondReady) {
        wanted_ = {};
        second_ = {};
        ready_();
    } else if (frameNumber() - askedAt_ > mostFrames) {
        wanted_ = {};
        second_ = {};
        showProblem("The animation did not load.");
    } else {
        if (!firstReady) {
            menu::natives::animationLoad.call(wanted_.file);
        }
        if (hasSecond && !secondReady) {
            menu::natives::animationLoad.call(second_.file);
        }
    }
}
