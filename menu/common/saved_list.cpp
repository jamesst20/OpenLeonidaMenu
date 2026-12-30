#include "common/saved_list.hpp"

using namespace ol;

namespace {

SavedSlots *named; /* the list with the slot that the keyboard is open for */

} // namespace

void SavedSlots::open() {
    for (Slot &slot : slots_) {
        slot.act = Use;
    }
    writeLabels();
}

void SavedSlots::write(TextWriter &out, int32_t slot) const {
    if (kind_.isEmpty(slot)) {
        out.append("Empty");
    } else if (slots_[slot].name[0] != '\0') {
        out.append(slots_[slot].name);
    } else {
        kind_.write(out, slot);
    }
}

void SavedSlots::writeLabels() {
    for (Slot &slot : slots_) {
        char label[sizeof slot.label];
        TextWriter out(label);
        write(out, slot.number);
        setSlotLabel(slot.label, label);
    }
}

/* While the menu is closed nobody sees what Left and Right chose, so a hotkey always uses the slot. */
void SavedSlots::confirm(int32_t number) {
    Slot &slot = slots_[number];
    const int32_t act = isMenuOpen() ? slot.act : Use;
    if (kind_.isEmpty(number)) {
        showProblem("This slot is empty.");
    } else if (act == Replace) {
        askToReplace(number);
    } else if (act == Rename) {
        rename(slot);
    } else if (act == Clear) {
        askToClear(number);
    } else {
        kind_.use(number);
    }
}

void SavedSlots::askToReplace(int32_t number) {
    if (kind_.canSave && !kind_.canSave()) {
        return;
    }
    char text[128];
    TextWriter(text).append(slots_[number].label, " is gone for good. What you have now takes its place.");
    ask("Replace what is saved here?", text, [this, number] { replace(slots_[number]); });
}

void SavedSlots::askToClear(int32_t number) {
    char text[96];
    TextWriter(text).append(slots_[number].label, " is gone for good.");
    ask("Clear what is saved here?", text, [this, number] { clear(slots_[number]); });
}

void SavedSlots::replace(Slot &slot) {
    if (!kind_.canSave || kind_.canSave()) {
        kind_.save(slot.number);
        slot.act = Use;
        writeLabels();
        showHelp("It is replaced.");
    }
}

void SavedSlots::rename(Slot &slot) {
    slot.act = Use;
    named = this;
    if (!typeSlotName(slot.name, [] { named->writeLabels(); })) {
        showProblem("The keyboard cannot open now.");
    }
}

void SavedSlots::clear(Slot &slot) {
    kind_.clear(slot.number);
    slot.act = Use;
    slot.name[0] = '\0';
    writeLabels();
    showHelp("It is cleared.");
}

int32_t SavedSlots::freeSlot() const {
    int32_t behind = slots_.size();
    while (behind > 0 && kind_.isEmpty(behind - 1)) {
        behind--;
    }
    if (behind < slots_.size()) {
        return behind;
    }
    int32_t slot = 0;
    while (slot < slots_.size() && !kind_.isEmpty(slot)) {
        slot++;
    }
    return slot;
}

void SavedSlots::saveNew() {
    const int32_t slot = freeSlot();
    if (kind_.canSave && !kind_.canSave()) {
        return;
    }
    if (slot == slots_.size()) {
        showProblem("There is no room for more. Replace or clear one of them.");
        return;
    }
    kind_.save(slot);
    slots_[slot].name[0] = '\0';
    writeLabels();
    char text[sizeof(SlotName) + 16];
    TextWriter(text).append("Saved: ", slots_[slot].label);
    showHelp(text);
}
