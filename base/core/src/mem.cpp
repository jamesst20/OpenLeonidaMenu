#include <stddef.h> // NOLINT(modernize-deprecated-headers): there is no <cstddef> here

/* Memory functions that the compiler may use for copies and initial values. The core runs inside the game without a
 * C library of its own. */

extern "C" {

void *memset(void *out, int value, size_t size) {
    auto *bytes = static_cast<unsigned char *>(out);
    for (size_t i = 0; i < size; i++) {
        bytes[i] = static_cast<unsigned char>(value);
    }
    return out;
}

void *memcpy(void *out, const void *in, size_t size) {
    auto *to = static_cast<unsigned char *>(out);
    const auto *from = static_cast<const unsigned char *>(in);
    for (size_t i = 0; i < size; i++) {
        to[i] = from[i];
    }
    return out;
}

void *memmove(void *out, const void *in, size_t size) {
    auto *to = static_cast<unsigned char *>(out);
    const auto *from = static_cast<const unsigned char *>(in);
    if (to < from) {
        return memcpy(out, in, size);
    }
    for (size_t i = size; i > 0; i--) {
        to[i - 1] = from[i - 1];
    }
    return out;
}

int memcmp(const void *a, const void *b, size_t size) {
    const auto *x = static_cast<const unsigned char *>(a);
    const auto *y = static_cast<const unsigned char *>(b);
    for (size_t i = 0; i < size; i++) {
        if (x[i] != y[i]) {
            return x[i] - y[i];
        }
    }
    return 0;
}
}
