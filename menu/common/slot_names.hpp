#pragma once

#include "ol/ol.hpp"

/* The slots of the settings, such as those of the garage, and the names that the player gives them. */

using SlotName = char[48];

/* Asks for a name with the keyboard. Without any letters, the slot has no name again. `named` runs after that. Returns
 * false when the keyboard cannot open now. */
bool typeSlotName(SlotName &name, void (*named)() = nullptr);

/* Changes the label of a slot's row. The menu may be drawing it, so one that is the same is left alone. */
template <size_t size> void setSlotLabel(char (&label)[size], const char *text) {
    if (!ol::sameText(label, text)) {
        ol::copyText(label, text);
    }
}

/* A text for each slot, such as its key in the settings: name0 to name99, or from another number on. */
template <int32_t size> struct SlotKeys {
    char text[size][16] = {};

    constexpr explicit SlotKeys(const char *name, int32_t first = 0) {
        for (int32_t i = 0; i < size; i++) {
            const int32_t number = first + i;
            char *out = text[i];
            for (const char *letter = name; *letter; letter++) {
                *out++ = *letter;
            }
            if (number >= 100) {
                *out++ = static_cast<char>('0' + (number / 100));
            }
            if (number >= 10) {
                *out++ = static_cast<char>('0' + (number / 10 % 10));
            }
            *out = static_cast<char>('0' + (number % 10));
        }
    }
};
