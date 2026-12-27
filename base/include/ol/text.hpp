#pragma once

#include "ol/types.hpp"

/* Text and numbers without the C library. */

namespace ol {

size_t textLength(const char *text);
bool sameText(const char *a, const char *b);
bool sameBytes(const void *a, const void *b, size_t size);

/* Copies as much of a text as there is room for, without half a letter at the end. Line breaks and the like become
 * spaces. */
void copyText(char *out, size_t size, const char *text, size_t length);

template <size_t size> void copyText(char (&out)[size], const char *text) {
    copyText(out, size, text, textLength(text));
}

/* Writes a number as hexadecimal, such as an address: append(Hex{address}) */
struct Hex {
    uint64_t number;
};

/* Writes a color as #RRGGBB: append(HexColor{color}) */
struct HexColor {
    uint32_t color;
};

/*
 * Builds text in an array, and cuts it off when that is full:
 *
 *     char line[64];
 *     TextWriter(line).append("Speed: ", speed, " km/h");
 */
class TextWriter {
  public:
    static constexpr int32_t maxDecimals = 6;

    TextWriter(char *buffer, size_t capacity);

    template <size_t size> explicit TextWriter(char (&buffer)[size]) : TextWriter(buffer, size) {}

    TextWriter &append(const char *text);
    TextWriter &append(char character);
    TextWriter &append(Hex hex);
    TextWriter &append(HexColor color);

    template <typename T>
        requires(__is_integral(T))
    TextWriter &append(T number) {
        return appendInteger(number);
    }

    template <typename First, typename Second, typename... Rest>
    TextWriter &append(const First &first, const Second &second, const Rest &...rest) {
        append(first);
        append(second);
        (append(rest), ...);
        return *this;
    }

    TextWriter &appendFixed(float number, int32_t decimals);

    [[nodiscard]] const char *text() const { return buffer_; }
    [[nodiscard]] size_t length() const { return length_; }

    /* When it is, some of the text may be missing. */
    [[nodiscard]] bool isFull() const { return length_ + 1 >= capacity_; }

  private:
    TextWriter &appendInteger(int64_t number);
    void appendDigits(uint64_t number, int32_t minDigits);

    char *buffer_;
    size_t capacity_;
    size_t length_ = 0;
};

/* Read all of a text as a number. False when any character is not part of one. */
bool parseInteger(const char *text, size_t length, int64_t &out);
bool parseFloat(const char *text, size_t length, float &out);

} // namespace ol
