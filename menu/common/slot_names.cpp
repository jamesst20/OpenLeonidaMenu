#include "common/slot_names.hpp"

using namespace ol;

namespace {

/* The one that the keyboard is open for. */
SlotName *typed;
void (*whenNamed)();

} // namespace

void typeSlotName(SlotName &name, void (*named)()) {
    if (isTyping()) {
        return;
    }
    typed = &name;
    whenNamed = named;
    typeText("Name", name, [](const char *text) {
        while (*text == ' ') {
            text++;
        }
        copyText(*typed, text);
        if (whenNamed) {
            whenNamed();
        }
    });
}
