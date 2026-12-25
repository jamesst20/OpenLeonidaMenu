#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>

#include "ol_loader/game.hpp"
#include "ol_loader/stub.hpp"

/* The steps that put the core into the game, in order. Each logs what it did or what went wrong. There are two ways,
 * for a game whose code can be changed and for one that hides it. */

namespace ol::loader {

/*
 * Allocates memory in the game near `hint`, which must be close enough to the game's code for a call.
 * A small stub in unused code space makes the game's own thread run mmap once, through the frame
 * hook; both are restored afterwards. Returns the address.
 */
std::optional<uint64_t> allocateInGame(const Game &game, uint64_t hint, size_t size);

/* Where the parts of the core are in the game. */
struct LoadedCore {
    static constexpr size_t trampolinesSize = 0x400;

    uint64_t trampolines; /* room for them */
    uint64_t codeHooks;   /* and for those of CodeHooks */
    uint64_t shared;      /* the SharedBlock */
    uint64_t tick;        /* the functions for the hooks */
    uint64_t pad;
    uint64_t render;
    uint64_t image;
    uint64_t sound;
};

/* Puts the core, its host table and the images in new memory inside the game. */
std::optional<LoadedCore> loadCore(const Game &game);

/* Points the game's frame, controller, render, image and sound calls at the core. If one fails, those
 * already in place are undone. */
bool installHooks(const Game &game, const LoadedCore &core);

/* The code for the start of the core's memory, which can only be written before it can be run. */
using TrampolineMaker = std::function<MachineCode(const LoadedCore &)>;

/* The same as loadCore for a game that hides its code. kstuff makes the system calls in the game that this needs. The
 * core's code can be run but not written, and the host table and the images are in memory that the loader shares. */
std::optional<LoadedCore> loadHiddenCore(const Game &game, const TrampolineMaker &trampolines);

/* The hooks for such a game: only the four in its data. The frames come from the controller's. */
class DataHooks {
  public:
    /* Reads what is in the slots now. Returns nothing when something is not as expected. */
    static std::optional<DataHooks> prepare(const Game &game);

    [[nodiscard]] MachineCode trampolines(const LoadedCore &core);

    /* If one fails, those already in place are undone. */
    [[nodiscard]] bool install(const Process &process) const;

  private:
    struct Slot {
        const char *name = "";
        uint64_t address = 0;
        uint64_t before = 0;
        uint64_t after = 0;
    };

    void undo(const Process &process, size_t count) const;

    std::array<Slot, 4> slots_; /* controller, render, image and sound */
    FrameCalls frame_ = {};
};

} // namespace ol::loader
