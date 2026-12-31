#include "common/melee.hpp"

using namespace ol;

namespace melee {

namespace {

/* What happens at some time in a clip, such as a step, a sound or a hit. */
struct ClipTag {
    uint8_t unknown[0x40];
    uint32_t name;
    uint32_t unused;
    float start; /* phases */
    float end;
};
static_assert(sizeof(ClipTag) == 0x50);

} // namespace

Move moveOf(uintptr_t person) {
    const uintptr_t task = findTask(person, TaskKind::MeleeMove);
    const uintptr_t state = task != 0 ? memory::readPointer(task + menu::values::meleeState.get()) : 0;
    if (state == 0) {
        return {};
    }
    return {
        .action = memory::readPointer(state + menu::values::meleeAction.get()),
        .clip = memory::readPointer(state + menu::values::meleeClip.get()),
        .phase = memory::read<float>(state + menu::values::meleePhase.get()),
    };
}

HitWindow hitsOf(uintptr_t clip) {
    constexpr uintptr_t countField = 0x1c;
    constexpr uintptr_t firstField = 0x20; /* counted from here */
    constexpr uint32_t countBits = 0x7fffffff;
    constexpr uint32_t mostTags = 512; /* the longest list of the game has fewer */
    constexpr uint64_t noList = 1;
    const uintptr_t list = memory::readPointer(clip + menu::values::clipTags.get());
    const uint32_t count = list != 0 ? memory::read<uint32_t>(list + countField) & countBits : 0;
    const uint64_t first = list != 0 ? memory::read<uint64_t>(list + firstField) : noList;
    HitWindow hits;
    if (count > mostTags || first == noList) {
        return hits;
    }
    for (uint32_t i = 0; i < count; i++) {
        const auto tag = memory::read<ClipTag>(list + firstField + first + (i * sizeof(ClipTag)));
        if (tag.name != textKeyOf("meleecontact") && tag.name != textKeyOf("meleecollision")) {
            continue;
        }
        if (!hits || tag.start < hits.start) {
            hits.start = tag.start;
        }
        hits.end = tag.end > hits.end ? tag.end : hits.end;
    }
    return hits;
}

} // namespace melee
