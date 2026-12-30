#pragma once

#include "ol/ol.hpp"

/* Such as "320 m" or "2.5 km". */
inline void writeDistance(ol::TextWriter &out, float metres) {
    constexpr float kilometre = 1000.0F;
    if (metres < kilometre) {
        out.append(static_cast<int32_t>(metres), ol::MenuText{" m"});
    } else {
        out.appendFixed(metres / kilometre, 1).append(ol::MenuText{" km"});
    }
}
