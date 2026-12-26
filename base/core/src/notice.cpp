#include "core/notice.hpp"

#include "ol/game.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

char notice[200];
uint64_t shownAt; /* microseconds */

} // namespace

void showNotice(const char *text) {
    TextWriter(notice).append(text);
    shownAt = clockMicroseconds();
}

const char *currentNotice() {
    constexpr uint64_t duration = 4'000'000; /* microseconds */
    if (notice[0] != '\0' && clockMicroseconds() - shownAt > duration) {
        endNotice();
    }
    return notice[0] != '\0' ? notice : nullptr;
}

void endNotice() {
    notice[0] = '\0';
}

} // namespace ol
