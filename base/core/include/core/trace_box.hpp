#pragma once

#include "ol/trace.hpp"
#include "ol/types.hpp"

namespace ol {

/*
 * The part of the shared block that only a build with `make TRACE=1` has: what the menu changed in the game, for
 * programs that listen to the events of the HTTP API. The core writes, and the loader passes it on. base/docs/TRACE.md
 * has the rest.
 */
struct TraceBox {
    enum class Kind : uint32_t {
        None,
        Write,   /* to the game's memory */
        Refused, /* a write to an address that may not be written */
        Native,  /* a call of one */
    };

    struct Record {
        static constexpr int32_t mostBytes = 16;

        Kind kind;
        uint32_t frame;            /* of the game, since the menu was loaded */
        uint64_t address;          /* that was written, or the routine of the native */
        uint64_t from;             /* the place in the menu's code that did it */
        uint32_t size;             /* bytes that were written, or the number of arguments */
        uint32_t times;            /* how often this place has done the same by now */
        uint8_t before[mostBytes]; /* what was there, or the first two arguments. Only the first 16 bytes. */
        uint8_t after[mostBytes];  /* what was written, or the result */
    };

    static constexpr uint32_t recordCount = 4096;

    volatile uint32_t written; /* so many in all. The place is this % recordCount, and it counts after the record. */
    volatile uint32_t missed;  /* those that another thread had at the same moment */
    Record records[recordCount];
};

static_assert(sizeof(TraceBox::Record) == 64, "the loader reads them one by one");

} // namespace ol
