#include "mods/mod_settings.hpp"

#include "mods/json_reader.hpp"

using namespace ol;

namespace {

/* As mods write them. The names here are the same in every language. */
struct ButtonName {
    const char *name;
    uint32_t button;
};

constexpr ButtonName buttonNames[] = {
    {.name = "D-Pad Left", .button = buttons::padLeft}, {.name = "D-Pad Right", .button = buttons::padRight},
    {.name = "D-Pad Up", .button = buttons::padUp},     {.name = "D-Pad Down", .button = buttons::padDown},
    {.name = "LB / L1", .button = buttons::l1},         {.name = "RB / R1", .button = buttons::r1},
    {.name = "LT / L2", .button = buttons::l2},         {.name = "RT / R2", .button = buttons::r2},
    {.name = "LS / L3", .button = buttons::l3},         {.name = "RS / R3", .button = buttons::r3},
    {.name = "RS/R3", .button = buttons::r3},           {.name = "Touchpad", .button = buttons::touchpad},
    {.name = "A / Cross", .button = buttons::cross},    {.name = "B / Circle", .button = buttons::circle},
    {.name = "X / Square", .button = buttons::square},  {.name = "Y / Triangle", .button = buttons::triangle},
};

/* The place of a part in a text, or nullptr. */
const char *findIn(const char *text, const char *part) {
    const size_t size = textLength(part);
    for (size_t left = textLength(text); left >= size; left--, text++) {
        if (sameBytes(text, part, size)) {
            return text;
        }
    }
    return nullptr;
}

const char *findLast(const char *text, const char *part) {
    const char *last = nullptr;
    for (const char *found = findIn(text, part); found; found = findIn(found + 1, part)) {
        last = found;
    }
    return last;
}

bool isDigit(char letter) {
    return letter >= '0' && letter <= '9';
}

/* Reads the number at the start of a text and moves behind it. */
bool takeNumber(const char *&text, int32_t &out) {
    constexpr int32_t mostDigits = 7;
    int32_t digits = 0;
    out = 0;
    for (; isDigit(*text) && digits < mostDigits; digits++) {
        out = (out * 10) + (*text++ - '0');
    }
    return digits > 0 && !isDigit(*text) && (*text != '.' || !isDigit(text[1]));
}

/* "from 25% to 200%" */
bool readRange(const char *about, IntRange &out) {
    constexpr const char *from = "from ";
    constexpr const char *to = " to ";
    const char *text = findLast(about, from);
    if (!text) {
        return false;
    }
    text += textLength(from);
    if (!takeNumber(text, out.min)) {
        return false;
    }
    text = findIn(text, to);
    if (!text) {
        return false;
    }
    text += textLength(to);
    return takeNumber(text, out.max) && out.max > out.min;
}

/* "Music volume: 100%  (press for +25%)", with a text about it that has the range. The label is then "Music volume". */
bool readSteps(char *label, const char *about, ModSetting::Steps &out) {
    constexpr const char *press = "(press for +";
    const char *const step = findIn(label, press);
    const char *const colon = step ? findIn(label, ": ") : nullptr;
    if (!colon || colon > step) {
        return false;
    }
    const char *text = colon + 2;
    const char *stepText = step + textLength(press);
    if (!takeNumber(text, out.value) || !takeNumber(stepText, out.range.step) || !readRange(about, out.range) ||
        out.range.step <= 0 || out.value < out.range.min || out.value > out.range.max) {
        return false;
    }
    char *end = label + (step - label);
    while (end > text && end[-1] == ' ') {
        end--;
    }
    *end = '\0';
    label[colon - label] = '\0';
    out.unit = text;
    out.shown = out.value;
    return true;
}

/* "--- AUDIO ---" becomes "AUDIO". */
bool readHeading(const char *&label, char *text) {
    constexpr const char *line = "---";
    const size_t size = textLength(label);
    const char *const last = findLast(label, line);
    if (size < 7 || !sameBytes(label, line, 3) || last + 3 != label + size || last == label) {
        return false;
    }
    char *end = text + (last - label);
    while (end > text && (end[-1] == ' ' || end[-1] == '-')) {
        end--;
    }
    *end = '\0';
    while (*label == '-' || *label == ' ') {
        label++;
    }
    return *label != '\0';
}

/* "Pad wheel button: RS / R3  (active: D-Pad Left + RS / R3)" */
uint32_t buttonsOf(const char *label) {
    const char *text = findLast(label, ": ");
    if (!text) {
        return 0;
    }
    text += 2;
    size_t size = textLength(text);
    while (size > 0 && (text[size - 1] == ')' || text[size - 1] == ' ')) {
        size--;
    }
    return buttonsIn(text, size);
}

void understand(ModSetting &setting, char *label) {
    if (setting.kind == ModSetting::Kind::Switch) {
        return;
    }
    if (readHeading(setting.label, label)) {
        setting.kind = ModSetting::Kind::Heading;
    } else if (readSteps(label, setting.about, setting.steps)) {
        setting.kind = ModSetting::Kind::Steps;
    } else {
        setting.waitsForButton = findIn(label, "[PRESS BUTTON") != nullptr;
        setting.buttons = buttonsOf(label);
    }
}

ModSetting readSetting(JsonReader &json) {
    ModSetting setting;
    json.object([&](const char *name) {
        if (sameText(name, "id")) {
            setting.id = json.text();
        } else if (sameText(name, "label")) {
            setting.label = json.text();
        } else if (sameText(name, "description")) {
            setting.about = json.text();
        } else if (sameText(name, "type")) {
            setting.kind = sameText(json.text(), "toggle") ? ModSetting::Kind::Switch : ModSetting::Kind::Button;
        } else if (sameText(name, "value")) {
            setting.isOn = json.isTrue();
        }
    });
    return setting;
}

} // namespace

uint32_t buttonsIn(const char *text, size_t size) {
    constexpr const char *plus = " + ";
    uint32_t found = 0;
    while (size > 0) {
        const ButtonName *match = nullptr;
        for (const ButtonName &each : buttonNames) {
            const size_t length = textLength(each.name);
            if (length <= size && sameBytes(text, each.name, length)) {
                match = &each;
            }
        }
        if (!match) {
            return 0;
        }
        found |= match->button;
        text += textLength(match->name);
        size -= textLength(match->name);
        if (size == 0) {
            break;
        }
        if (size <= textLength(plus) || !sameBytes(text, plus, textLength(plus))) {
            return 0;
        }
        text += textLength(plus);
        size -= textLength(plus);
    }
    return found;
}

int32_t ModSetting::Steps::pressesTo(int32_t wanted) const {
    constexpr int32_t most = 100;
    int32_t now = value;
    for (int32_t presses = 0; presses < most; presses++) {
        if (now == wanted) {
            return presses;
        }
        const int32_t next = now + range.step < range.max ? now + range.step : range.max;
        now = now >= range.max ? range.min : next;
    }
    return -1;
}

bool ModSettings::read(char *json) {
    pages_.clear();
    settings_.clear();
    JsonReader reader(json);
    reader.object([&](const char *name) {
        if (!sameText(name, "menus")) {
            return;
        }
        reader.list([&] {
            ModPage page = {.first = settings_.size()};
            reader.object([&](const char *field) {
                if (sameText(field, "id")) {
                    page.id = reader.text();
                } else if (sameText(field, "title")) {
                    page.title = reader.text();
                } else if (sameText(field, "items")) {
                    reader.list([&] { settings_.add(readSetting(reader)); });
                }
            });
            page.count = settings_.size() - page.first;
            pages_.add(page);
        });
    });
    if (!reader.isFine()) {
        pages_.clear();
        settings_.clear();
        return false;
    }
    for (const ModPage &page : pages_) {
        for (ModSetting &setting : settingsOf(page)) {
            setting.page = page.id;
            if (setting.label[0] != '\0') {
                understand(setting, json + (setting.label - json)); /* the same place, which may be changed */
            }
        }
    }
    return true;
}

ModSetting *ModSettings::find(const char *pageId, const char *id) {
    for (const ModPage &page : pages_) {
        if (!sameText(page.id, pageId)) {
            continue;
        }
        for (ModSetting &setting : settingsOf(page)) {
            if (sameText(setting.id, id)) {
                return &setting;
            }
        }
    }
    return nullptr;
}
