#pragma once

#include "core/atomic.hpp"
#include "core/search.hpp"

/* What is on the quick wheel, drawn on the render thread. */

namespace ol {

inline constexpr int32_t mostSlices = 8;

/* The tick changes the slices only while the wheel is closed. */
struct WheelView {
    Atomic<bool> isOpen;
    Atomic<int32_t> chosen;       /* a slice, or -1 */
    Atomic<int32_t> size;         /* the slices, clockwise with the first one in the middle at the top */
    PageRow slices[mostSlices];   /* rows that stay in place */
    Atomic<const Item *> changed; /* the row whose new value is shown after closing, or nullptr */
};

extern WheelView wheelView;

/* Writes what letting go does with a row. */
void writeWheelNote(TextWriter &out, const Item &item);

/* For the feature. */
void renderWheel();
void forgetWheelObjects();

} // namespace ol
