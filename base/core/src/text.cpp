#include "ol/text.hpp"

namespace ol {

size_t textLength(const char *text) {
    size_t length = 0;
    while (text[length]) {
        length++;
    }
    return length;
}

bool sameText(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

bool sameBytes(const void *a, const void *b, size_t size) {
    const auto *x = static_cast<const uint8_t *>(a);
    const auto *y = static_cast<const uint8_t *>(b);
    for (size_t i = 0; i < size; i++) {
        if (x[i] != y[i]) {
            return false;
        }
    }
    return true;
}

void copyText(char *out, size_t size, const char *text, size_t length) {
    /* The first byte of a letter in UTF-8 is none of these. */
    const auto isInsideLetter = [](char byte) { return (static_cast<uint8_t>(byte) & 0xC0U) == 0x80U; };
    size_t end = length;
    if (end >= size) {
        end = size - 1;
        while (end > 0 && isInsideLetter(text[end])) {
            end--;
        }
    }
    for (size_t i = 0; i < size; i++) {
        const char byte = i < end ? text[i] : '\0';
        out[i] = i < end && static_cast<uint8_t>(byte) < ' ' ? ' ' : byte;
    }
}

TextWriter::TextWriter(char *buffer, size_t capacity) : buffer_(buffer), capacity_(capacity) {
    if (capacity > 0) {
        buffer[0] = '\0';
    }
}

TextWriter &TextWriter::append(char character) {
    if (length_ + 1 < capacity_) {
        buffer_[length_++] = character;
        buffer_[length_] = '\0';
    }
    return *this;
}

TextWriter &TextWriter::append(const char *text) {
    while (*text) {
        append(*text++);
    }
    return *this;
}

TextWriter &TextWriter::append(HexColor color) {
    append('#');
    for (uint32_t bits = 24; bits > 0; bits -= 4) {
        append("0123456789ABCDEF"[(color.color >> (bits - 4)) & 0xFU]);
    }
    return *this;
}

TextWriter &TextWriter::append(Hex hex) {
    constexpr uint32_t digitBits = 4;
    uint32_t bits = digitBits;
    while (bits < 64 && (hex.number >> bits) != 0) {
        bits += digitBits;
    }
    append("0x");
    while (bits > 0) {
        bits -= digitBits;
        append("0123456789abcdef"[(hex.number >> bits) & 0xFU]);
    }
    return *this;
}

void TextWriter::appendDigits(uint64_t number, int32_t minDigits) {
    char digits[24];
    int32_t count = 0;
    do {
        digits[count++] = static_cast<char>('0' + (number % 10));
        number /= 10;
    } while (number != 0 || count < minDigits);
    while (count > 0) {
        append(digits[--count]);
    }
}

TextWriter &TextWriter::appendInteger(int64_t number) {
    auto magnitude = static_cast<uint64_t>(number);
    if (number < 0) {
        append('-');
        magnitude = 0 - magnitude;
    }
    appendDigits(magnitude, 1);
    return *this;
}

TextWriter &TextWriter::appendFixed(float number, int32_t decimals) {
    if (number != number) {
        return append("nan");
    }
    if (decimals < 0) {
        decimals = 0;
    }
    if (decimals > maxDecimals) {
        decimals = maxDecimals;
    }

    const bool negative = number < 0.0F;
    const double magnitude = negative ? -static_cast<double>(number) : static_cast<double>(number);
    uint64_t scale = 1;
    for (int32_t i = 0; i < decimals; i++) {
        scale *= 10;
    }

    const double scaled = (magnitude * static_cast<double>(scale)) + 0.5;
    if (scaled >= 9.0e18) {
        return append(negative ? "-inf" : "inf");
    }
    const auto total = static_cast<uint64_t>(scaled);
    if (negative && total != 0) {
        append('-');
    }
    appendDigits(total / scale, 1);
    if (decimals > 0) {
        append('.');
        appendDigits(total % scale, decimals);
    }
    return *this;
}

namespace {

/* Steps over a sign. Returns whether it is a minus. */
bool takeSign(const char *&text, size_t &length) {
    if (length > 0 && (*text == '-' || *text == '+')) {
        length--;
        return *text++ == '-';
    }
    return false;
}

constexpr bool isDigit(char character) {
    return character >= '0' && character <= '9';
}

} // namespace

bool parseInteger(const char *text, size_t length, int64_t &out) {
    const bool negative = takeSign(text, length);
    if (length == 0) {
        return false;
    }
    uint64_t value = 0;
    for (size_t i = 0; i < length; i++) {
        if (!isDigit(text[i]) || value > (UINT64_MAX / 10)) {
            return false;
        }
        value = (value * 10) + static_cast<uint64_t>(text[i] - '0');
    }
    out = static_cast<int64_t>(negative ? 0 - value : value);
    return true;
}

bool parseFloat(const char *text, size_t length, float &out) {
    const bool negative = takeSign(text, length);
    double value = 0.0;
    double place = 0.0;
    size_t digits = 0;
    for (size_t i = 0; i < length; i++) {
        const char character = text[i];
        if (character == '.' && place == 0.0) {
            place = 0.1;
            continue;
        }
        if (!isDigit(character)) {
            return false;
        }
        const double digit = character - '0';
        if (place == 0.0) {
            value = (value * 10.0) + digit;
        } else {
            value += place * digit;
            place *= 0.1;
        }
        digits++;
    }
    if (digits == 0) {
        return false;
    }
    out = static_cast<float>(negative ? -value : value);
    return true;
}

} // namespace ol
