#pragma once

#include "common/tasks.hpp"

/* Fights without guns, as the game plays them. */

namespace melee {

inline constexpr uint64_t strike = 0x8; /* a punch or a kick, and not a grab */

/* One move of somebody who fights: a blow, a grab, a block. */
struct Move {
    uintptr_t action = 0;
    uintptr_t clip = 0;
    float phase = 0.0F; /* how much of the clip has played, 0 to 1 */

    explicit operator bool() const { return action != 0 && clip != 0; }

    [[nodiscard]] bool has(uint64_t anyOf) const {
        return (ol::memory::read<uint64_t>(action + menu::values::meleeActionKind.get()) & anyOf) != 0;
    }

    [[nodiscard]] float secondsTo(float laterPhase) const {
        return (laterPhase - phase) * ol::memory::read<float>(clip + menu::values::clipSeconds.get());
    }

    /* The same move, and not another one of its kind that began since. */
    [[nodiscard]] bool goesOnFrom(const Move &earlier) const {
        return action == earlier.action && clip == earlier.clip && phase >= earlier.phase;
    }
};

/* What they do right now, or an empty move. The person is the game's own object. */
Move moveOf(uintptr_t person);

/* The phases of a clip in which it can hit somebody or something. */
struct HitWindow {
    float start = -1.0F;
    float end = -1.0F;

    explicit operator bool() const { return start >= 0.0F; }
};

/* From its first hit to its last, or an empty window when it has none. */
HitWindow hitsOf(uintptr_t clip);

} // namespace melee
