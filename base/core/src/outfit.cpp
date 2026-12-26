#include "ol/outfit.hpp"
#include "core/outfit_abi.hpp"

namespace ol {

namespace {

using GameOutfit = detail::GameOutfit;
using UnusedOptions = detail::OutfitLoadOptions;

using FindOutfit = GameOutfit(uint64_t model, uint32_t variant);

} // namespace

/* The game answers with another variant when there is no such one. */
bool Outfit::exists(uint64_t model, uint32_t variant) {
    auto *const find = addresses::outfitFind.function<FindOutfit>();
    return find && static_cast<uint32_t>(find(model, variant).id) == variant;
}

Outfit Outfit::startLoading(uint64_t model, uint32_t variant) {
    alignas(16) static uint8_t result[0x40];
    auto *const find = addresses::outfitFind.function<FindOutfit>();
    auto *const load = addresses::outfitLoad.function<void(const GameOutfit *, int32_t, void *, UnusedOptions)>();
    if (!find || !load) {
        return {};
    }
    const GameOutfit found = find(model, variant);
    if (found.id == 0) {
        return {};
    }
    load(&found, 0, result, {});
    return {.id = found.id, .variant = found.variant};
}

bool Outfit::isLoaded() const {
    return natives::outfitLoaded.call<bool>(id, variant);
}

void Outfit::release() const {
    if (auto *const release = addresses::outfitRelease.function<void(const GameOutfit *)>()) {
        const GameOutfit outfit = {.id = id, .variant = variant};
        release(&outfit);
    }
}

} // namespace ol
