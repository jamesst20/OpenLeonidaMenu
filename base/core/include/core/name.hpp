#pragma once

#include "ol/types.hpp"

namespace ol {

/* Some texts put together while compiling. */
struct Name {
    char text[64] = {};

    template <typename... Parts> explicit constexpr Name(const Parts *...parts) {
        int32_t length = 0;
        const auto append = [&](const char *part) {
            for (int32_t i = 0; part[i] != '\0'; i++) {
                text[length++] = part[i];
            }
        };
        (append(parts), ...);
    }
};

} // namespace ol
