#pragma once

#include "ol/overlay.hpp"
#include "ol/text.hpp"

/* Text for the htmlText of a text field, in the game's menu font. */

namespace ol {

inline constexpr int32_t htmlCapacity = 512;

void writeHtmlFont(TextWriter &out, const TextSpan &span);

/* One aligned paragraph. */
void writeHtmlLine(TextWriter &out, Align align, List<const TextSpan> spans);

/* A choice and its place in the list, to the right: "Rain  2 / 7". */
void writeHtmlChoice(TextWriter &out, const TextSpan &name, int32_t position, int32_t count);

} // namespace ol
