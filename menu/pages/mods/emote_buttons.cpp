#include "mods/emote_buttons.hpp"

using namespace ol;

namespace {

struct WheelButton {
    const char *id;
    uint32_t button;
    const char *name; /* together with R3 */
};

/* The first free one is used. */
constexpr WheelButton wheelButtons[] = {
    {.id = "DPAD_DOWN", .button = buttons::padDown, .name = "R3 + D-pad Down"},
    {.id = "DPAD_UP", .button = buttons::padUp, .name = "R3 + D-pad Up"},
    {.id = "DPAD_RIGHT", .button = buttons::padRight, .name = "R3 + D-pad Right"},
    {.id = "DPAD_LEFT", .button = buttons::padLeft, .name = "R3 + D-pad Left"},
};
constexpr const WheelButton &atFirst = wheelButtons[3];
constexpr uint32_t lineAtFirst = buttons::r3 | buttons::padUp; /* of the conga line */

struct Value {
    const char *text = nullptr; /* nullptr when it is not there */
    size_t size = 0;

    [[nodiscard]] bool is(const char *other) const {
        return text && size == textLength(other) && sameBytes(text, other, size);
    }
};

/* `start` is all up to the value, such as "pad_mod":" there. The file has no spaces between them. */
Value findValue(const char *json, const char *start) {
    const size_t length = textLength(start);
    for (size_t left = textLength(json); left >= length; left--, json++) {
        if (sameBytes(json, start, length)) {
            Value value = {.text = json + length};
            while (value.text[value.size] != '\0' && value.text[value.size] != '"') {
                value.size++;
            }
            return value;
        }
    }
    return {};
}

uint32_t wheelButtonOf(const Value &value) {
    for (const WheelButton &each : wheelButtons) {
        if (value.is(each.id)) {
            return each.button;
        }
    }
    return 0;
}

bool has(List<const uint32_t> taken, uint32_t buttons) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const uint32_t each : taken) {
        if (each == buttons) {
            return true;
        }
    }
    return false;
}

const WheelButton *findFree(List<const uint32_t> taken, uint32_t line, emoteButtons::IsUsed isHotkey) {
    const WheelButton *ofHotkey = nullptr;
    for (const WheelButton &each : wheelButtons) {
        const uint32_t both = buttons::r3 | each.button;
        if (both == line || has(taken, both)) {
            continue;
        }
        if (!isHotkey(both)) {
            return &each;
        }
        ofHotkey = ofHotkey ? ofHotkey : &each;
    }
    return ofHotkey;
}

} // namespace

emoteButtons::Choice emoteButtons::choose(const char *saved, List<const uint32_t> taken, IsUsed isHotkey,
                                          TextWriter &out) {
    const bool isNew = saved[0] == '\0';
    const Value button = findValue(saved, R"("pad_button":")");
    const Value other = findValue(saved, R"("pad_mod":")");
    if (!isNew && (!button.is("RS") || !other.is(atFirst.id))) {
        return {};
    }
    constexpr uint32_t first = buttons::r3 | atFirst.button;
    if (!has(taken, first) && !isHotkey(first)) {
        return {};
    }
    uint32_t line = lineAtFirst;
    if (!isNew) {
        const Value lineButton = findValue(saved, R"("conga_pad":")");
        const bool isWithR3 = findValue(saved, R"("conga_pad_mod":")").is("RS");
        line = isWithR3 ? buttons::r3 | wheelButtonOf(lineButton) : 0;
    }
    const WheelButton *const free = findFree(taken, line, isHotkey);
    if (!free || free == &atFirst) {
        return {};
    }
    if (isNew) {
        /* It fills in the rest. An older version number would bring the first buttons back. */
        out.append(R"({"settings":{"pad_button":"RS","pad_mod":")", free->id, R"(","version":15}})");
        return {.name = free->name};
    }
    for (const char *at = saved; at != other.text; at++) {
        out.append(*at);
    }
    out.append(free->id, other.text + other.size);
    return {.name = out.isFull() ? nullptr : free->name};
}
