#pragma once

#include "ol/offsets.hpp"
#include "ol/trace.hpp"
#include "ol/types.hpp"

/*
 * Calling the game's script natives:
 *
 *     const Vec3 position = natives::entityPosition.call<Vec3>(player, true);
 *     menu::natives::setHealth.call(player, 200);
 *
 * Call natives only from a feature's hooks or a menu item, which run on the game's script thread.
 */

namespace ol {

/* One argument or a part of the result. */
union NativeSlot {
    uint64_t u;
    int64_t i;
    float f;
    const char *s;
    void *p;
};

/* What a native gets. Arguments and the result are in buffers that the caller owns. */
struct NativeContext {
    NativeSlot *args;
    NativeSlot *result;    /* at least 16 bytes, zeros before the call */
    int32_t argumentCount; /* a negative one makes the native overwrite its first argument */
    uint8_t reserved[0x34];
};

static_assert(sizeof(NativeContext) == 0x48, "the context must match the game");

using NativeHandler = void(NativeContext *);

/* The arguments of one call, and then its result. NativeId::call() is the short way. */
class NativeCall {
  public:
    static constexpr int32_t maxArguments = 28;

    template <typename... Args> explicit NativeCall(const Args &...args) { (push(args), ...); }

    template <typename T>
        requires(__is_integral(T) || __is_enum(T))
    void push(T value) {
        pushBits(static_cast<uint64_t>(static_cast<int64_t>(value)));
    }

    void push(float value) { pushBits(__builtin_bit_cast(uint32_t, value)); }
    void push(double value) = delete;
    void push(const void *pointer) { pushBits(reinterpret_cast<uintptr_t>(pointer)); }

    void push(const Handle &handle) {
        pushBits(handle.lo);
        pushBits(handle.hi);
    }

    /* An Entity. */
    template <typename T>
        requires requires(const T &entity) { entity.handle(); }
    void push(const T &entity) {
        push(entity.handle());
    }

    void push(const Vec3 &vector) { push(__builtin_bit_cast(Handle, vector)); }

    OL_PART_OF_CALLER void run(NativeHandler *handler) {
        NativeContext context = {.args = args_, .result = result_, .argumentCount = count_, .reserved = {}};
        handler(&context);
        if (trace::level >= 2) {
            trace::native(reinterpret_cast<uintptr_t>(handler), args_, count_, result_);
        }
    }

    template <typename Result> [[nodiscard]] Result result() const {
        if constexpr (__is_same(Result, bool)) {
            return result_[0].u != 0;
        } else if constexpr (__is_same(Result, float)) {
            return result_[0].f;
        } else if constexpr (__is_same(Result, Handle)) {
            return {result_[0].u, result_[1].u};
        } else if constexpr (__is_constructible(Result, const Handle &)) {
            return Result(result<Handle>());
        } else if constexpr (__is_same(Result, Vec3)) {
            return __builtin_bit_cast(Vec3, result<Handle>());
        } else {
            return static_cast<Result>(result_[0].i);
        }
    }

  private:
    /* Arguments past the limit are dropped rather than written out of bounds. */
    void pushBits(uint64_t bits) {
        if (count_ < maxArguments) {
            args_[count_++].u = bits;
        }
    }

    NativeSlot args_[maxArguments];
    NativeSlot result_[4] = {};
    int32_t count_ = 0;
};

/* A native of the game. */
struct NativeId : OffsetId {
    /* Calls it. Without calling, the result is zero when it is not known for this game version. */
    template <typename Result = void, typename... Args> OL_PART_OF_CALLER Result call(const Args &...args) const {
        NativeCall call(args...);
        if (NativeHandler *handler = this->handler()) {
            call.run(handler);
        }
        if constexpr (!__is_same(Result, void)) {
            return call.template result<Result>();
        }
    }

    /* nullptr when it is not known for this game version. */
    [[nodiscard]] NativeHandler *handler() const { return reinterpret_cast<NativeHandler *>(raw()); }
};

} // namespace ol

#include "ol_ids.hpp"
