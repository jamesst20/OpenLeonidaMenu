#include "core/button_use.hpp"

#include "ol/text.hpp"

namespace ol {

namespace {

constexpr int32_t most = 8;
UsedButtons others[most]; /* without buttons behind the last one */
char users[most][48];

} // namespace

void keepButtonsFree(List<const UsedButtons> used) {
    for (int32_t i = 0; i < most; i++) {
        others[i] = used.contains(i) ? used[i] : UsedButtons{};
        TextWriter(users[i]).append(others[i].user);
        others[i].user = users[i];
    }
}

const UsedButtons *otherUserOf(uint32_t buttons) {
    for (const UsedButtons &each : others) {
        if (areAllHeld(each.buttons, buttons)) {
            return &each;
        }
    }
    return nullptr;
}

bool areOthersInUse(uint32_t held) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const UsedButtons &each : others) {
        if (areAllHeld(held, each.buttons)) {
            return true;
        }
    }
    return false;
}

void resetButtonUse() {
    keepButtonsFree({});
}

} // namespace ol
