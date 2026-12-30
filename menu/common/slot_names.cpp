#include "common/slot_names.hpp"

using namespace ol;

namespace {

/* The one that the keyboard is open for. */
SlotName *typed;
void (*whenNamed)();

} // namespace

bool typeSlotName(SlotName &name, void (*named)()) {
    if (isTyping()) {
        return false;
    }
    typed = &name;
    whenNamed = named;
    return typeText("Name", name, [](const char *text) {
        while (*text == ' ') {
            text++;
        }
        copyText(*typed, text);
        if (whenNamed) {
            whenNamed();
        }
    });
}
