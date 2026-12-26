#pragma once

#include "ol/offsets.hpp"
#include "ol/types.hpp"

namespace ol {

/* The registers of the processor where the game's code was interrupted. Changes to them are kept. */
struct Registers {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rdi, rsi, rbp, rbx, rdx, rcx, rax;
    uint64_t flags;
};

/*
 * Runs a routine of the menu each time the game comes to a place in its code. For what no native and no variable of the
 * game can do:
 *
 *     CodeHook noFall(menu::addresses::fallDamage, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57}, [](Registers &registers) {
 *         return isFallHarmless ? CodeHook::Next::Return : CodeHook::Next::GoOn;
 *     });
 *
 *     noFall.install();
 *
 * It stays in place until the game closes, so the routine has to do nothing while its option is off. It runs in the
 * middle of the game's work, on any of its threads: read and write memory there, but call no function of the game.
 */
class CodeHook {
  public:
    enum class Next : uint8_t {
        Return, /* leaves the function of the game. Only right at its start */
        GoOn,
    };
    using Routine = Next(Registers &registers);

    /* `code` is what the game has there: whole instructions of at least 5 bytes together, that work at any address and
     * that nothing jumps into. */
    template <size_t size>
    constexpr CodeHook(AddressId place, const uint8_t (&code)[size], Routine *routine)
        : place_(place), routine_(routine), codeSize_(size) {
        static_assert(size >= 5 && size <= sizeof code_, "a hook takes the place of 5 to 16 bytes");
        for (size_t i = 0; i < size; i++) {
            code_[i] = code[i];
        }
    }

    /* Takes a moment. Can be called again and again, and does nothing once it was. */
    void install() const;
    [[nodiscard]] bool isInstalled() const;

  private:
    AddressId place_;
    Routine *routine_;
    uint32_t codeSize_;
    uint8_t code_[16] = {};
};

} // namespace ol
