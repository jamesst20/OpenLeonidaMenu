#pragma once

#include "ol/types.hpp"

/*
 * For those who work on a menu: a build with `make TRACE=1` tells the programs that listen to the events of the HTTP
 * API each write to the game's memory, and with `make TRACE=2` each call of a native too. base/docs/TRACE.md has the
 * rest. A usual build has none of this in it.
 */

#ifndef OL_TRACE
#define OL_TRACE 0
#endif

/* For what leads to a call of a native. Then the call is a part of the code that makes it, and the trace names that
 * code instead of a function that all callers share. */
#if OL_TRACE >= 2
#define OL_PART_OF_CALLER [[gnu::always_inline]]
#else
#define OL_PART_OF_CALLER
#endif

namespace ol {

union NativeSlot;

namespace trace {

inline constexpr int32_t level = OL_TRACE;

#if OL_TRACE >= 1
/* Before the write itself, so that it sees what is there. `from` is the place in the menu's code that writes. */
void write(uintptr_t address, const void *data, size_t size, bool isRefused, const void *from);

/* After the call, straight from the code that called. */
void native(uintptr_t handler, const NativeSlot *arguments, int32_t count, const NativeSlot *result);
#else
/* A usual build has nothing of it. */
inline void write(uintptr_t /*address*/, const void * /*data*/, size_t /*size*/, bool /*isRefused*/,
                  const void * /*from*/) {}
inline void native(uintptr_t /*handler*/, const NativeSlot * /*arguments*/, int32_t /*count*/,
                   const NativeSlot * /*result*/) {}
#endif

} // namespace trace

} // namespace ol
