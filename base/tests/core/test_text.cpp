#include "check.hpp"

#include "ol/text.hpp"

#include <optional>

using namespace ol;

namespace {

template <typename T> std::string textOf(T value) {
    char text[32];
    TextWriter(text).append(value);
    return text;
}

std::string fixed(float value, int32_t decimals) {
    char text[32];
    TextWriter(text).appendFixed(value, decimals);
    return text;
}

std::optional<int64_t> integerIn(std::string_view text) {
    int64_t number = 0;
    return parseInteger(text.data(), text.size(), number) ? std::optional(number) : std::nullopt;
}

std::optional<float> floatIn(std::string_view text) {
    float number = 0.0F;
    return parseFloat(text.data(), text.size(), number) ? std::optional(number) : std::nullopt;
}

} // namespace

TEST(writesNumbers) {
    CHECK_EQUAL(textOf(0), "0");
    CHECK_EQUAL(textOf(42), "42");
    CHECK_EQUAL(textOf(-42), "-42");
    CHECK_EQUAL(textOf(INT64_MIN), "-9223372036854775808");

    CHECK_EQUAL(fixed(1.5F, 2), "1.50");
    CHECK_EQUAL(fixed(-0.004F, 2), "0.00");
    CHECK_EQUAL(fixed(123.456F, 1), "123.5");
    CHECK_EQUAL(fixed(-2.25F, 1), "-2.3");
    CHECK_EQUAL(fixed(0.06F, 4), "0.0600");
    CHECK_EQUAL(fixed(7.0F, 0), "7");
    CHECK_EQUAL(fixed(NAN, 2), "nan");
}

TEST(writesHexadecimal) {
    CHECK_EQUAL(textOf(Hex{0}), "0x0");
    CHECK_EQUAL(textOf(Hex{0x401000}), "0x401000");
    CHECK_EQUAL(textOf(Hex{UINT64_MAX}), "0xffffffffffffffff");
}

TEST(joinsParts) {
    char text[32];
    TextWriter(text).append("Speed: ", 12, " km/h", '!');
    CHECK_EQUAL(text, "Speed: 12 km/h!");
}

TEST(cutsOffWhatDoesNotFit) {
    char text[4];
    TextWriter out(text);
    out.append("hello");
    CHECK_EQUAL(text, "hel");
    CHECK_EQUAL(out.length(), 3);
    CHECK(out.isFull());
}

TEST(readsNumbers) {
    CHECK(integerIn("123") == 123);
    CHECK(integerIn("-7") == -7);
    CHECK(integerIn("+5") == 5);
    CHECK(!integerIn(""));
    CHECK(!integerIn("-"));
    CHECK(!integerIn("12a"));

    CHECK(floatIn("0.125") == 0.125F);
    CHECK(floatIn("-3") == -3.0F);
    CHECK(floatIn("1.") == 1.0F);
    CHECK(floatIn(".5") == 0.5F);
    CHECK(!floatIn("1.2.3"));
    CHECK(!floatIn("abc"));
    CHECK(!floatIn(""));
}
