#pragma once

#include "game.hpp"
#include "ol/native.hpp"

#include <algorithm>

namespace ol::test {

/*
 * A stand-in for a native that keeps its last call:
 *
 *     using SetHealth = test::Recorded<menu::natives::setHealth>;
 *
 *     SetHealth::use();
 *     test::choose("Full heal");
 *     CHECK_EQUAL(SetHealth::count, 1);
 *     CHECK_EQUAL(SetHealth::args[2].i, 200);
 */
template <NativeId id> struct Recorded {
    static inline int32_t count;
    static inline NativeSlot args[NativeCall::maxArguments];
    static inline uint64_t result; /* what it answers */

    /* Takes the native's place, and forgets earlier calls. */
    static void use() {
        count = 0;
        result = 0;
        std::ranges::fill(args, NativeSlot{});
        put(id, run);
    }

    /* Arguments that belong together, such as a position. */
    template <typename T> static T argument(int32_t first) {
        T value;
        __builtin_memcpy(&value, &args[first], sizeof value);
        return value;
    }

  private:
    static void run(NativeContext *context) {
        count++;
        std::copy_n(context->args, context->argumentCount, args);
        context->result[0].u = result;
    }
};

} // namespace ol::test
