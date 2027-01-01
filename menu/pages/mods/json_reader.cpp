#include "mods/json_reader.hpp"

using namespace ol;

namespace {

bool isSpace(char letter) {
    return letter == ' ' || letter == '\t' || letter == '\r' || letter == '\n';
}

bool isDigit(char letter) {
    return letter >= '0' && letter <= '9';
}

/* The four digits behind \u, or -1. */
int32_t codeAt(const char *digits) {
    int32_t code = 0;
    for (int32_t i = 0; i < 4; i++) {
        const char digit = digits[i];
        const bool isNumber = isDigit(digit);
        const auto lower = static_cast<char>(static_cast<uint8_t>(digit) | 0x20U);
        if (!isNumber && (lower < 'a' || lower > 'f')) {
            return -1;
        }
        code = (code * 16) + (isNumber ? digit - '0' : lower - 'a' + 10);
    }
    return code;
}

/* In UTF-8. It never needs more room than the digits had. */
char *writeCode(char *out, uint32_t code) {
    if (code < 0x80) {
        *out++ = static_cast<char>(code);
        return out;
    }
    const int32_t more = 1 + (code >= 0x800 ? 1 : 0) + (code >= 0x10000 ? 1 : 0); /* bytes behind the first one */
    constexpr uint8_t firsts[] = {0, 0xC0, 0xE0, 0xF0};
    *out++ = static_cast<char>(firsts[more] | (code >> (6 * static_cast<uint32_t>(more))));
    for (int32_t i = more - 1; i >= 0; i--) {
        *out++ = static_cast<char>(0x80U | ((code >> (6 * static_cast<uint32_t>(i))) & 0x3FU));
    }
    return out;
}

/* Reads what is behind "\u", and the second half of a letter that has two. Returns the text behind it, or nullptr. */
const char *readCode(const char *digits, uint32_t &out) {
    const int32_t code = codeAt(digits);
    if (code < 0) {
        return nullptr;
    }
    out = static_cast<uint32_t>(code);
    digits += 4;
    const bool isFirstHalf = out >= 0xD800 && out < 0xDC00;
    if (isFirstHalf && digits[0] == '\\' && digits[1] == 'u') {
        const int32_t second = codeAt(digits + 2);
        if (second >= 0xDC00 && second < 0xE000) {
            out = 0x10000 + ((out - 0xD800) << 10U) + (static_cast<uint32_t>(second) - 0xDC00);
            return digits + 6;
        }
    }
    if (out == 0 || (out >= 0xD800 && out < 0xE000)) {
        out = '?';
    }
    return digits;
}

char meaningOf(char escaped) {
    switch (escaped) {
    case 'n':
    case 'r':
    case 't':
    case 'b':
    case 'f':
        return ' ';
    default:
        return escaped;
    }
}

} // namespace

char JsonReader::next() {
    while (isSpace(*at_)) {
        at_++;
    }
    return *at_;
}

bool JsonReader::take(char expected) {
    if (next() != expected) {
        fail();
        return false;
    }
    at_++;
    return true;
}

/* Nothing is read from now on. */
void JsonReader::fail() {
    static char end[1];
    isFine_ = false;
    at_ = end;
}

const char *JsonReader::text() {
    if (next() != '"') {
        return "";
    }
    char *const start = at_ + 1;
    char *out = start;
    const char *in = start;
    while (*in != '"') {
        if (*in == '\0') {
            fail();
            return "";
        }
        if (*in != '\\') {
            *out++ = *in++;
            continue;
        }
        in++;
        if (*in == 'u') {
            uint32_t code = 0;
            in = readCode(in + 1, code);
            if (!in) {
                fail();
                return "";
            }
            out = writeCode(out, code);
        } else if (*in != '\0') {
            *out++ = meaningOf(*in++);
        }
    }
    at_ = start + (in - start) + 1;
    *out = '\0';
    return start;
}

bool JsonReader::isTrue() {
    const bool isIt = next() == 't';
    skip();
    return isIt;
}

float JsonReader::number() {
    const bool isNegative = next() == '-';
    double value = 0.0;
    double parts = 1.0; /* that the last digit is counted in */
    bool isBehindPoint = false;
    for (const char *at = at_ + (isNegative ? 1 : 0); isDigit(*at) || (*at == '.' && !isBehindPoint); at++) {
        if (*at == '.') {
            isBehindPoint = true;
            continue;
        }
        value = (value * 10.0) + (*at - '0');
        parts *= isBehindPoint ? 10.0 : 1.0;
    }
    skip();
    return static_cast<float>((isNegative ? -value : value) / parts);
}

/* Returns the place behind it, or nullptr. */
char *JsonReader::skipText() {
    for (char *in = at_ + 1; *in != '\0'; in++) {
        if (*in == '"') {
            return in + 1;
        }
        if (*in == '\\' && in[1] != '\0') {
            in++;
        }
    }
    return nullptr;
}

/* Over the next value, with all that is in it. */
void JsonReader::skip() {
    int32_t depth = 0;
    do {
        const char letter = next();
        if (letter == '\0') {
            fail();
            return;
        }
        if (letter == '"') {
            at_ = skipText();
            if (!at_) {
                fail();
                return;
            }
        } else if (letter == '{' || letter == '[') {
            depth++;
            at_++;
        } else if (letter == '}' || letter == ']') {
            depth--;
            at_++;
        } else if (letter == ',' || letter == ':') {
            at_++;
        } else {
            while (*at_ != '\0' && *at_ != ',' && *at_ != '}' && *at_ != ']' && *at_ != ':' && !isSpace(*at_)) {
                at_++;
            }
        }
    } while (depth > 0);
}
