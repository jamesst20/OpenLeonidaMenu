#pragma once

/* Whether one text comes before another in a list, where "Stage 2" comes before "Stage 10". */
constexpr bool comesBefore(const char *a, const char *b) {
    const auto isDigit = [](char c) { return c >= '0' && c <= '9'; };
    const auto readNumber = [isDigit](const char *&text) {
        int number = 0;
        while (isDigit(*text)) {
            number = (number * 10) + (*text++ - '0');
        }
        return number;
    };

    while (*a != '\0' && *b != '\0') {
        if (isDigit(*a) && isDigit(*b)) {
            const int first = readNumber(a);
            const int second = readNumber(b);
            if (first != second) {
                return first < second;
            }
        } else if (*a != *b) {
            return static_cast<unsigned char>(*a) < static_cast<unsigned char>(*b);
        } else {
            a++;
            b++;
        }
    }
    return *a == '\0' && *b != '\0';
}
