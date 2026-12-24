#include "ol/overlay.hpp"

#include "core/view.hpp"

namespace ol {

namespace {

Overlay overlay = {};

} // namespace

void clearOverlay() {
    __builtin_memset(&overlay, 0, sizeof overlay);
}

const Overlay &currentOverlay() {
    return overlay;
}

bool showOverlayText(const TextBox &box, List<const TextSpan> spans) {
    if (overlay.count >= mostOverlayLines) {
        return false;
    }
    OverlayLine &line = overlay.lines[overlay.count];
    TextWriter html(line.html);
    writeHtmlLine(html, box.align, spans);
    if (html.isFull()) { /* cut off, so no longer valid */
        __builtin_memset(&line, 0, sizeof line);
        return false;
    }
    line.box = box;
    overlay.count++;
    return true;
}

} // namespace ol
