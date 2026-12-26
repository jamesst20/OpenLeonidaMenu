#include "core/hud.hpp"

#include "ol/log.hpp"
#include "ol/memory.hpp"
#include "ol/native.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

/* A movie and what holds it. */
struct Target {
    const void *holder = nullptr;
    uintptr_t movie = 0;
    uintptr_t context = 0;

    friend bool operator==(const Target &a, const Target &b) = default;
};

Target target;
Target candidate;
int32_t candidateRenders;

/* The object a structure points at, or 0. */
uintptr_t objectAt(uintptr_t base, ValueId place) {
    const uintptr_t object = base ? memory::readPointer(base + place.get()) : 0;
    return (object & 7U) == 0 ? object : 0;
}

bool startsWith(const char *text, const char *start) {
    while (*start && *text == *start) {
        text++;
        start++;
    }
    return *start == '\0';
}

bool isHudMovie(uintptr_t movie) {
    constexpr int32_t longestPath = 128;
    const uintptr_t definition = objectAt(movie, values::movieDef);
    const uintptr_t path = definition ? memory::readPointer(definition + values::defPath.get()) : 0;
    if (!path) {
        return false;
    }
    char asset[24];
    TextWriter(asset).append(',', values::hudAsset.get(), ',');
    const char *text = reinterpret_cast<const char *>(path);
    for (int32_t i = 0; i < longestPath && text[i]; i++) {
        if (startsWith(text + i, asset)) {
            return true;
        }
    }
    return false;
}

uint32_t childrenOf(uintptr_t movie) {
    const uintptr_t stage = objectAt(movie, values::movieStage);
    const uintptr_t slot = objectAt(stage, values::stageRoot);
    const uintptr_t root = slot ? memory::readPointer(slot) : 0;
    return root ? memory::read<uint32_t>(root + values::rootChildren.get()) : 0;
}

/* Several movies share the HUD's asset. The one on screen is the only one with a full root. */
bool isHudOnScreen(uintptr_t movie) {
    constexpr uint32_t fewestChildren = 10;
    return isHudMovie(movie) && childrenOf(movie) >= fewestChildren;
}

} // namespace

void resetHud() {
    target = {};
    candidate = {};
    candidateRenders = 0;
}

void *selectHud(const void *holder, void (*dropped)()) {
    /* Renders a HUD movie must survive before it is used, so one still loading is left alone. */
    constexpr int32_t settleRenders = 60;
    const uintptr_t movie = objectAt(reinterpret_cast<uintptr_t>(holder), values::holderMovie);
    const Target now = {.holder = holder, .movie = movie, .context = objectAt(movie, values::movieContext)};
    if (now.context && now == target) {
        candidateRenders = 0;
        return reinterpret_cast<void *>(now.context);
    }
    if (holder == target.holder) {
        dropped();
        target = {};
        log("[ol] gfx hud movie replaced");
    }
    if (!now.context || !isHudOnScreen(now.movie)) {
        return nullptr;
    }
    if (now != candidate) {
        candidate = now;
        candidateRenders = 0;
    }
    /* The current target resets this count, so another holder only wins once it stops rendering. */
    if (++candidateRenders < settleRenders) {
        return nullptr;
    }
    dropped();
    target = now;
    candidateRenders = 0;
    return reinterpret_cast<void *>(now.context);
}

} // namespace ol
