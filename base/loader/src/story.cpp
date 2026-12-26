#include "ol_loader/story.hpp"

#include <algorithm>
#include <array>
#include <string_view>

#include "ol/text.hpp"

namespace ol::loader {

namespace {

bool isHud(const Game &game, uint64_t movie) {
    const uint64_t definition = game.process.readPointer(movie + game.value(values::movieDef));
    const uint64_t address = definition ? game.process.readPointer(definition + game.value(values::defPath)) : 0;
    const auto path = game.process.read<std::array<char, 128>>(address);
    if (address == 0 || !path) {
        return false;
    }
    char asset[24];
    TextWriter(asset).append(',', game.value(values::hudAsset), ',');
    const auto end = std::ranges::find(*path, '\0');
    return std::string_view(path->begin(), end).find(asset) != std::string_view::npos;
}

uint32_t childrenOf(const Game &game, uint64_t movie) {
    const uint64_t stage = game.process.readPointer(movie + game.value(values::movieStage));
    const uint64_t slot = stage ? game.process.readPointer(stage + game.value(values::stageRoot)) : 0;
    const uint64_t root = slot ? game.process.readPointer(slot) : 0;
    return root ? game.process.read<uint32_t>(root + game.value(values::rootChildren)).value_or(0) : 0;
}

} // namespace

bool isStoryHudLoaded(const Game &game) {
    constexpr uint32_t mostMovies = 64;
    constexpr uint32_t fewestChildren = 10; /* of the HUD on screen; other movies share its asset */
    const Process &process = game.process;
    const uint64_t list = process.readPointer(game.address(addresses::movieList));
    const uint64_t entries = list ? process.readPointer(list + game.value(values::movieListEntries)) : 0;
    if (entries == 0) {
        return false;
    }
    const uint32_t count = process.read<uint32_t>(list + game.value(values::movieListCount)).value_or(0);
    for (uint64_t i = 0; i < std::min(count, mostMovies); i++) {
        const uint64_t entry = process.readPointer(entries + (i * sizeof(uint64_t)));
        const uint64_t holder = entry ? process.readPointer(entry + game.value(values::entryHolder)) : 0;
        const uint64_t movie = holder ? process.readPointer(holder + game.value(values::holderMovie)) : 0;
        if (movie && childrenOf(game, movie) >= fewestChildren && isHud(game, movie)) {
            return true;
        }
    }
    return false;
}

} // namespace ol::loader
