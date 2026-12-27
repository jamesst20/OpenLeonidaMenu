#include "core/store.hpp"

#include "core/controls.hpp"
#include "ol/feature.hpp"
#include "ol/log.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

/* A part of the file. */
struct Span {
    const char *text;
    size_t length;

    static constexpr bool isBlank(char character) { return character == ' ' || character == '\t' || character == '\r'; }

    [[nodiscard]] Span trimmed() const {
        Span span = *this;
        while (span.length > 0 && isBlank(span.text[0])) {
            span.text++;
            span.length--;
        }
        while (span.length > 0 && isBlank(span.text[span.length - 1])) {
            span.length--;
        }
        return span;
    }

    /* The part up to a character, or all of it. */
    [[nodiscard]] Span until(char character) const {
        size_t end = 0;
        while (end < length && text[end] != character) {
            end++;
        }
        return {.text = text, .length = end};
    }

    /* What is left after a part and the character behind it. */
    [[nodiscard]] Span after(const Span &part) const {
        const size_t start = part.length + 1;
        return start < length ? Span{.text = text + start, .length = length - start} : Span{.text = text, .length = 0};
    }
};

constexpr int32_t mostInLine = 8192;

uint64_t savedHash; /* of the settings as last loaded or saved */
Span loaded;        /* the text of the file, which stays in memory */

/* FNV-1a, which goes on from the hash of the text before. */
uint64_t hashOfText(const char *text, size_t length, uint64_t hash) {
    for (size_t i = 0; i < length; i++) {
        hash = (hash ^ static_cast<uint8_t>(text[i])) * 0x100000001b3;
    }
    return hash;
}

/* Calls `visit` for the settings of the base and all features, until it returns false. */
template <typename Visit> void eachSetting(Visit visit) {
    for (const Setting &setting : baseSettings) {
        if (!visit(setting)) {
            return;
        }
    }
    for (const Feature *feature : menuDefinition.features) {
        for (const Setting &setting : feature->settings) {
            if (!visit(setting)) {
                return;
            }
        }
    }
}

const Setting *findSetting(const Span &key) {
    const Setting *found = nullptr;
    eachSetting([&](const Setting &setting) {
        if (textLength(setting.key()) == key.length && sameBytes(setting.key(), key.text, key.length)) {
            found = &setting;
        }
        return !found;
    });
    return found;
}

void writeSetting(const Setting &setting, TextWriter &out) {
    out.append(setting.key(), '=');
    setting.write(out);
}

/* One line at a time, as there is no room for a second copy of the file. */
uint64_t hashOfSettings() {
    static char line[mostInLine];
    uint64_t hash = 0xcbf29ce484222325;
    eachSetting([&hash](const Setting &setting) {
        TextWriter writer(line);
        writeSetting(setting, writer);
        hash = hashOfText(line, writer.length(), hash);
        return true;
    });
    return hash;
}

/* Calls `visit` for each line with a key and a value. */
template <typename Visit> void eachLine(Span text, Visit visit) {
    while (text.length > 0) {
        const Span whole = text.until('\n');
        const Span line = whole.trimmed();
        const Span key = line.until('=');
        if (line.length > 0 && line.text[0] != '#' && key.length != line.length) {
            visit(line, key.trimmed(), line.after(key).trimmed());
        }
        text = text.after(whole);
    }
}

void readAll(const Span &text) {
    eachLine(text, [](const Span & /*line*/, const Span &key, const Span &value) {
        if (const Setting *setting = findSetting(key)) {
            setting->read(value.text, value.length);
        }
    });
}

void checkKeys() {
    eachSetting([](const Setting &setting) {
        if (findSetting({.text = setting.key(), .length = textLength(setting.key())}) != &setting) {
            char line[96];
            TextWriter(line).append("[ol] two settings are called ", setting.key());
            log(line);
        }
        return true;
    });
}

constexpr char noColorText[] = "none";

/* Only #RRGGBB and the text for no color. */
bool readColor(const Span &text, uint32_t &out) {
    constexpr size_t length = 7;
    if (text.length + 1 == sizeof noColorText && sameBytes(text.text, noColorText, text.length)) {
        out = noColor;
        return true;
    }
    if (text.length != length || text.text[0] != '#') {
        return false;
    }
    uint32_t color = 0;
    for (size_t i = 1; i < length; i++) {
        const char digit = text.text[i];
        const bool isLetter = (digit >= 'A' && digit <= 'F') || (digit >= 'a' && digit <= 'f');
        if (!isLetter && (digit < '0' || digit > '9')) {
            return false;
        }
        const uint32_t value = static_cast<uint8_t>(digit) & 0xFU; /* a letter has 1 to 6 there */
        color = (color << 4U) | (isLetter ? value + 9 : value);
    }
    out = color;
    return true;
}

/* Numbers are written as 6 of these characters each, without anything in between. */
constexpr char digits[] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_";
constexpr int32_t digitsOfNumber = 6;
constexpr uint32_t bitsOfDigit = 6;

void writeNumber(TextWriter &out, uint32_t number) {
    for (int32_t digit = digitsOfNumber - 1; digit >= 0; digit--) {
        out.append(digits[(number >> (static_cast<uint32_t>(digit) * bitsOfDigit)) & 0x3fU]);
    }
}

/* False when they are not all digits. */
bool readNumber(const char *text, uint32_t &out) {
    out = 0;
    for (int32_t i = 0; i < digitsOfNumber; i++) {
        uint32_t digit = 0;
        while (digits[digit] != text[i]) {
            if (digits[digit++] == '\0') {
                return false;
            }
        }
        out = (out << bitsOfDigit) | digit;
    }
    return true;
}

/* Up to the first that is not a number. The rest becomes 0. */
void readNumbers(Span text, List<uint32_t> out) {
    for (uint32_t &number : out) {
        if (text.length < digitsOfNumber || !readNumber(text.text, number)) {
            number = 0;
            text.length = 0;
        } else {
            text = {.text = text.text + digitsOfNumber, .length = text.length - digitsOfNumber};
        }
    }
}

} // namespace

bool Setting::isFor(const void *value) const {
    switch (kind_) {
    case Kind::Toggle:
        return toggle_ == value;
    case Kind::Number:
        return number_.value == value;
    case Kind::Decimal:
        return decimal_.value == value;
    case Kind::Choice:
        return choice_.index == value;
    case Kind::Color:
        return color_ == value;
    case Kind::Numbers:
        return numbers_.first == value;
    }
    return false;
}

bool Setting::isNormal() const {
    switch (kind_) {
    case Kind::Toggle:
        return *toggle_ == (initial_ != 0);
    case Kind::Number:
        return *number_.value == number_.range->initial;
    case Kind::Decimal: {
        const float nearby = decimal_.range->step * 0.5F; /* steps add up to almost the same */
        const float away = *decimal_.value - decimal_.range->initial;
        return -nearby < away && away < nearby;
    }
    case Kind::Choice:
        return *choice_.index == initial_;
    case Kind::Color:
        return *color_ == noColor;
    case Kind::Numbers:
        for (int32_t i = 0; i < numbers_.size; i++) {
            if (numbers_.first[i] != 0) {
                return false;
            }
        }
        return true;
    }
    return true;
}

void Setting::reset() const {
    switch (kind_) {
    case Kind::Toggle:
        *toggle_ = initial_ != 0;
        break;
    case Kind::Number:
        *number_.value = number_.range->initial;
        break;
    case Kind::Decimal:
        *decimal_.value = decimal_.range->initial;
        break;
    case Kind::Choice:
        *choice_.index = initial_;
        break;
    case Kind::Color:
        *color_ = noColor;
        break;
    case Kind::Numbers:
        readNumbers({.text = "", .length = 0}, {numbers_.first, numbers_.size});
        break;
    }
}

void Setting::write(TextWriter &out) const {
    switch (kind_) {
    case Kind::Toggle:
        out.append(*toggle_ ? '1' : '0');
        break;
    case Kind::Number:
        out.append(*number_.value);
        break;
    case Kind::Decimal:
        out.appendFixed(*decimal_.value, 4);
        break;
    case Kind::Choice:
        out.append(*choice_.index);
        break;
    case Kind::Color:
        if (*color_ == noColor) {
            out.append(noColorText);
        } else {
            out.append(HexColor{*color_});
        }
        break;
    case Kind::Numbers: {
        List<const uint32_t> used(numbers_.first, numbers_.size);
        while (used.size() > 0 && used[used.size() - 1] == 0) {
            used = {used.begin(), used.size() - 1};
        }
        for (const uint32_t number : used) {
            writeNumber(out, number);
        }
        break;
    }
    }
}

void Setting::read(const char *text, size_t length) const {
    if (kind_ == Kind::Numbers) {
        readNumbers({.text = text, .length = length}, {numbers_.first, numbers_.size});
        return;
    }
    if (kind_ == Kind::Color) {
        readColor({.text = text, .length = length}, *color_);
        return;
    }
    if (kind_ == Kind::Decimal) {
        float number = 0.0F;
        if (parseFloat(text, length, number)) {
            *decimal_.value = clamp(number, decimal_.range->min, decimal_.range->max);
        }
        return;
    }
    int64_t number = 0;
    if (!parseInteger(text, length, number)) {
        return;
    }
    if (kind_ == Kind::Toggle) {
        *toggle_ = number != 0;
    } else if (kind_ == Kind::Number) {
        const auto &[value, range] = number_;
        *value = static_cast<int32_t>(clamp<int64_t>(number, range->min, range->max));
    } else if (number >= 0 && number < choice_.names.size()) {
        *choice_.index = static_cast<int32_t>(number);
    }
}

const Setting *settingFor(const void *value) {
    const Setting *found = nullptr;
    eachSetting([&](const Setting &setting) {
        if (setting.isFor(value)) {
            found = &setting;
        }
        return !found;
    });
    return found;
}

const Setting *settingFor(const Item &item) {
    switch (item.kind()) {
    case ItemKind::Number:
        return settingFor(item.number().value);
    case ItemKind::Decimal:
        return settingFor(item.decimal().value);
    case ItemKind::Choice:
        return settingFor(item.choice().index);
    default:
        return nullptr;
    }
}

void loadSettings(const char *text, size_t length) {
    eachSetting([](const Setting &setting) {
        setting.reset();
        return true;
    });
    checkKeys();
    loaded = {.text = text, .length = text ? length : 0};
    readAll(loaded);
    savedHash = hashOfSettings();
}

bool haveSettingsChanged() {
    const uint64_t hash = hashOfSettings();
    const bool isChanged = hash != savedHash;
    savedHash = hash;
    return isChanged;
}

size_t writeSettings(TextWriter &out) {
    size_t length = 0;
    const auto endLine = [&] {
        out.append('\n');
        length = out.isFull() ? length : out.length();
        return !out.isFull();
    };
    eachSetting([&](const Setting &setting) {
        writeSetting(setting, out);
        return endLine();
    });
    /* They belong to another version of the menu, or to another menu with the same folder. */
    eachLine(loaded, [&](const Span &line, const Span &key, const Span & /*value*/) {
        if (!out.isFull() && !findSetting(key)) {
            for (size_t i = 0; i < line.length; i++) {
                out.append(line.text[i]);
            }
            endLine();
        }
    });
    if (out.isFull()) {
        log("[ol] too many settings, the last ones are not saved");
    }
    return length;
}

} // namespace ol
