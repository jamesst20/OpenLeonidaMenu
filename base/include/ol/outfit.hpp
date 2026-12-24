#pragma once

#include "ol/native.hpp"
#include "ol/types.hpp"

namespace ol {

/* The clothes of a person. They only fit the model they were made for. */
struct Outfit {
    uint64_t id = 0;
    uint32_t variant = 0;

    /* Whether the model has this variant. */
    static bool exists(uint64_t model, uint32_t variant);

    /* Each model has some variants, 0 for the normal one. Returns an empty outfit when there is no such one. */
    static Outfit startLoading(uint64_t model, uint32_t variant);

    explicit operator bool() const { return id != 0; }

    [[nodiscard]] bool isLoaded() const;

    /* Call when it is worn, or not needed any more. */
    void release() const;
};

inline constexpr auto outfitNeeds = listOf<addresses::outfitFind, addresses::outfitLoad, addresses::outfitRelease,
                                           natives::outfitLoaded, natives::pedWear>;

} // namespace ol
