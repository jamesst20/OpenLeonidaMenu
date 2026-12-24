#pragma once

#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>

/*
 * A test is found and run by itself:
 *
 *     TEST(addsNumbers) {
 *         CHECK(1 + 1 > 1);
 *         CHECK_EQUAL(1 + 1, 2);
 *     }
 */

namespace check {

bool add(void (*test)());
void fail(const char *file, int line, const std::string &message);

template <typename T> std::string describe(const T &value) {
    std::ostringstream out;
    if constexpr (std::is_null_pointer_v<T>) {
        out << "nullptr";
    } else if constexpr (std::is_convertible_v<T, std::string_view>) {
        out << '"' << value << '"';
    } else if constexpr (std::is_enum_v<T>) {
        out << static_cast<long long>(value);
    } else if constexpr (std::is_integral_v<T>) {
        out << +value;
    } else {
        out << value;
    }
    return out.str();
}

/* Texts by what they say, and numbers without a difference that comes from rounding. */
template <typename A, typename B> bool isEqual(const A &a, const B &b) {
    if constexpr (std::is_convertible_v<A, std::string_view> && std::is_convertible_v<B, std::string_view>) {
        return std::string_view(a) == std::string_view(b);
    } else if constexpr (std::is_floating_point_v<A> || std::is_floating_point_v<B>) {
        return std::abs(static_cast<double>(a) - static_cast<double>(b)) < 1e-5;
    } else if constexpr (std::is_integral_v<A> && std::is_integral_v<B>) {
        return static_cast<long long>(a) == static_cast<long long>(b);
    } else {
        return a == b;
    }
}

template <typename A, typename B>
void equal(const char *file, int line, const char *text, const A &actual, const B &expected) {
    if (!isEqual(actual, expected)) {
        fail(file, line, std::string(text) + " is " + describe(actual) + ", expected " + describe(expected));
    }
}

} // namespace check

#define TEST(name)                                                                                                     \
    static void name();                                                                                                \
    [[maybe_unused]] static const bool name##Added = check::add(name);                                                 \
    static void name()

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            check::fail(__FILE__, __LINE__, #condition " is false");                                                   \
        }                                                                                                              \
    } while (false)

#define CHECK_EQUAL(actual, expected) check::equal(__FILE__, __LINE__, #actual, actual, expected)
