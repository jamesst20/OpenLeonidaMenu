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

void writeColor(TextWriter &out, uint32_t color) {
    out.append('#');
    for (uint32_t digit = 0; digit < 6; digit++) {
        out.append("0123456789ABCDEF"[(color >> (20 - (4 * digit))) & 0xFU]);
    }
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
    out.append(R"(<font face="$font30" size=")", span.size, R"(" color=")");
    writeColor(out, span.color);
    out.append("\">");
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
        {.text = chosen, .size = name.size, .color = name.color},
        {.text = " / ", .size = name.size, .color = slashColor},
        {.text = total, .size = name.size, .color = name.color},
    };
    writeHtmlLine(out, Align::Right, spans);
}

} // namespace ol
