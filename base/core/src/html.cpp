#include "core/html.hpp"

namespace ol {

namespace {

constexpr uint32_t slashColor = 0x8C8C8C;

const char *nameOf(Align align) {
    switch (align) {
    case Align::Center:
        return "center";
    case Align::Right:
        return "right";
    default:
        return "left";
    }
}

/* The game knows its fonts by number. */
int32_t numberOf(TextFont font) {
    constexpr int32_t numbers[] = {30, 12, 13, 15, 14, 21, 22, 19, 26};
    static_assert(count(numbers) == static_cast<int32_t>(TextFont::Handwriting) + 1, "every font needs its number");
    return numbers[static_cast<int32_t>(font)];
}

void writeEscaped(TextWriter &out, const char *text) {
    for (; text && *text; text++) {
        switch (*text) {
        case '&':
            out.append("&amp;");
            break;
        case '<':
            out.append("&lt;");
            break;
        case '>':
            out.append("&gt;");
            break;
        default:
            out.append(*text);
            break;
        }
    }
}

} // namespace

void writeHtmlFont(TextWriter &out, const TextSpan &span) {
    out.append(R"(<font face="$font)", numberOf(span.font), R"(" size=")", span.size, R"(" color=")");
    out.append(HexColor{span.color}).append("\">");
    writeEscaped(out, span.text);
    out.append("</font>");
}

void writeHtmlLine(TextWriter &out, Align align, List<const TextSpan> spans) {
    out.append("<p align=\"", nameOf(align), "\">");
    for (const TextSpan &span : spans) {
        writeHtmlFont(out, span);
    }
    out.append("</p>");
}

void writeHtmlChoice(TextWriter &out, const TextSpan &name, int32_t position, int32_t count) {
    char chosen[128];
    char total[16];
    TextWriter(chosen).append(name.text, "   ", position);
    TextWriter(total).append(count);
    const TextSpan spans[] = {
        {.text = chosen, .size = name.size, .color = name.color, .font = name.font},
        {.text = " / ", .size = name.size, .color = slashColor, .font = name.font},
        {.text = total, .size = name.size, .color = name.color, .font = name.font},
    };
    writeHtmlLine(out, Align::Right, spans);
}

} // namespace ol
