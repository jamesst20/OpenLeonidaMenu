#include "core/row_id.hpp"

#include "ol/hash.hpp"

namespace ol {

namespace {

constexpr int32_t mostGiven = 2048;
uint32_t given[mostGiven]; /* the IDs on the page of RowIds, as hashes */

constexpr bool isLetterOrDigit(char character) {
    return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9');
}

/* The end of a part in brackets, or nullptr when none starts here. */
const char *afterBrackets(const char *text) {
    if (*text != '(') {
        return nullptr;
    }
    while (*text != '\0' && *text != ')') {
        text++;
    }
    return *text == ')' ? text + 1 : nullptr;
}

void appendName(TextWriter &out, const char *label, bool withBrackets) {
    bool hasGap = false;
    while (*label != '\0') {
        if (const char *after = withBrackets ? nullptr : afterBrackets(label)) {
            label = after;
            hasGap = true;
            continue;
        }
        const char letter = nextPlainLetter(label);
        if (!isLetterOrDigit(letter)) {
            hasGap = true;
            continue;
        }
        if (hasGap && out.length() > 0) {
            out.append('_');
        }
        hasGap = false;
        out.append(letter);
    }
}

/* A unit or a count in brackets does not belong to the name, unless there is nothing else. */
struct RowName {
    char text[rowIdCapacity - 8] = {}; /* a number may follow */

    explicit RowName(const Item &item) {
        const char *const source = item.fixedId() ? item.fixedId() : item.label();
        TextWriter out(text);
        appendName(out, source, false);
        if (out.length() == 0) {
            appendName(out, source, true);
        }
        if (out.length() == 0) {
            out.append('x', Hex{textKeyOf(source)}); /* such as a label in Japanese */
        }
    }
};

} // namespace

void writeNameAsId(TextWriter &out, const char *text) {
    appendName(out, text, true);
}

void writeRowId(TextWriter &out, const Page &page, const Item &item) {
    RowIds ids;
    for (const Item &other : page.items) {
        if (&other == &item) {
            ids.write(out, item);
            return;
        }
        if (!other.isOnlyText()) {
            char text[rowIdCapacity];
            TextWriter unused(text);
            ids.write(unused, other);
        }
    }
}

const Item *findRowById(const Page &page, const char *id) {
    RowIds ids;
    for (const Item &item : page.items) {
        if (item.isOnlyText()) {
            continue;
        }
        char text[rowIdCapacity];
        TextWriter out(text);
        ids.write(out, item);
        if (sameText(text, id)) {
            return &item;
        }
    }
    return nullptr;
}

bool RowIds::isGiven(uint32_t hash) const {
    for (int32_t i = 0; i < size_; i++) {
        if (given[i] == hash) {
            return true;
        }
    }
    return false;
}

/* The number may give the name of another row: "Guard", "Guard" and "Guard 2" are guard, guard_2 and guard_2_2. */
void RowIds::write(TextWriter &out, const Item &item) {
    const RowName name(item);
    char text[rowIdCapacity];
    TextWriter(text).append(name.text);
    for (int32_t number = 2; isGiven(textKeyOf(text)); number++) {
        TextWriter(text).append(name.text, '_', number);
    }
    if (size_ < mostGiven) {
        given[size_++] = textKeyOf(text);
    }
    out.append(static_cast<const char *>(text));
}

} // namespace ol
