#pragma once

#include "fake_process.hpp"

#include "ol_loader/game.hpp"

#include <algorithm>

#include <sys/mman.h>

namespace ol::loader {

/* A game of the version 01.003.001 that hides its code, as it looks from outside. */
class HiddenGame {
  public:
    static constexpr size_t codeSize = 0x8ecc000;
    static constexpr size_t imageSize = 0xe700000;
    static constexpr uint64_t padRoutine = 0x900001230; /* of the system's library */

    HiddenGame() {
        image_ = mmap(nullptr, imageSize, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        mprotect(image_, codeSize, PROT_NONE); /* reading code ends the test */
        const auto base = reinterpret_cast<uint64_t>(image_);
        fakeProcess = {.mappings = {{base, base + codeSize, 4}, {base + codeSize, base + imageSize, 3}},
                       .log = {},
                       .title = "PPSA01547",
                       .version = "01.003.001",
                       .base = base};
        game.process = Process(1);
        game.process.lookAtCode(base);
        game.title = fakeProcess.title;
        game.build = findBuild(game.title, fakeProcess.version);
        game.base = base;
        put(addresses::acquireSlot, game.address(addresses::acquireRoutine));
        put(addresses::imageSlot, game.address(addresses::imageRoutine));
        put(addresses::soundSlot, game.address(addresses::soundRoutine));
        put(addresses::padSlot, padRoutine);
    }
    ~HiddenGame() {
        munmap(image_, imageSize);
        fakeProcess = {};
    }
    HiddenGame(const HiddenGame &) = delete;
    HiddenGame &operator=(const HiddenGame &) = delete;

    [[nodiscard]] uint64_t get(AddressId place) const { return *reinterpret_cast<uint64_t *>(game.address(place)); }
    void put(AddressId place, uint64_t value) const { *reinterpret_cast<uint64_t *>(game.address(place)) = value; }

    Game game;

  private:
    void *image_;
};

} // namespace ol::loader
