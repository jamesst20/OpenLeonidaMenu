#pragma once

#include "ol/ol.hpp"

/*
 * Reads JSON where it stands in memory, from its start to its end:
 *
 *     JsonReader json(text);
 *     json.object([&](const char *name) {
 *         if (ol::sameText(name, "title")) {
 *             title = json.text();
 *         }
 *     });
 *
 * Texts are decoded in their own place, so they are there for as long as that memory. A value that nobody reads is left
 * out, and so is one of another kind than was asked for.
 */
class JsonReader {
  public:
    /* It ends with a zero, and is changed. */
    explicit JsonReader(char *text) : at_(text) {}

    /* Calls the function with each name. It may read the value that belongs to it. */
    template <typename Read> void object(Read read) {
        each('{', '}', [&] {
            const char *const name = text();
            take(':');
            readOrSkip([&] { read(name); });
        });
    }

    /* Calls the function for each value. */
    template <typename Read> void list(Read read) {
        each('[', ']', [&] { readOrSkip(read); });
    }

    /* Empty when it is something else. */
    const char *text();
    bool isTrue();
    float number(); /* 0 when it is something else */

    /* False for a text that is no JSON, or that ends too early. */
    [[nodiscard]] bool isFine() const { return isFine_; }

  private:
    char next();
    bool take(char expected);
    void skip();
    char *skipText();
    void fail();

    template <typename Read> void readOrSkip(Read read) {
        next();
        const char *const before = at_;
        read();
        if (at_ == before) {
            skip();
        }
    }

    template <typename Read> void each(char first, char last, Read read) {
        if (next() != first) {
            return;
        }
        at_++;
        if (next() == last) {
            at_++;
            return;
        }
        do {
            read();
        } while (isFine_ && next() == ',' && take(','));
        if (isFine_ && !take(last)) {
            fail();
        }
    }

    char *at_;
    bool isFine_ = true;
};
