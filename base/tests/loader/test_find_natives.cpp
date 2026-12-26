#include "check.hpp"

#include "ol_loader/verify.hpp"

#include <cstring>

using namespace ol::loader;

namespace {

using Code = std::vector<uint8_t>;

void put(Code &code, size_t place, std::initializer_list<uint8_t> bytes) {
    std::copy(bytes.begin(), bytes.end(), code.begin() + static_cast<std::ptrdiff_t>(place));
}

void putUid(Code &code, size_t place, uint8_t load, uint64_t uid) {
    put(code, place, {0x48, 0x8b, load, 0x48, 0xb9});
    std::memcpy(&code[place + 5], &uid, sizeof uid);
    put(code, place + 13, {0x48, 0x89, 0x08});
}

constexpr uint64_t uid = 0xbaf45734dd937c4e;

/* The start and the end of the handler at 0x71a0790 in 01.002.001, at 0x40. */
Code realHandler() {
    Code code(0x200, 0xcc);
    put(code, 0x40, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56, 0x53, 0x48, 0x83, 0xec, 0x18});
    put(code, 0x4d, {0x4c, 0x8b, 0x3d, 0x04, 0x98, 0x64, 0x03, 0x48, 0x89, 0xfb, 0x49, 0x8b, 0x07});
    put(code, 0x5a, {0x48, 0x89, 0x45, 0xe0, 0x83, 0x7f, 0x10, 0x00, 0x78, 0x7b});
    putUid(code, 0xdf, 0x03, uid);
    return code;
}

} // namespace

TEST(findsARealHandler) {
    const auto found = findNatives(realHandler());
    CHECK_EQUAL(found.size(), 1U);
    CHECK_EQUAL(found[0].uid, uid);
    CHECK_EQUAL(found[0].start, 0x40U);
}

TEST(findsOneWithAMoveAndALongJump) {
    Code code(0x400, 0xcc);
    put(code, 0x20, {0x55, 0x48, 0x89, 0xe5, 0x53, 0x50, 0x90, 0x83, 0x7f, 0x10, 0x00, 0x48, 0x89, 0xfb});
    put(code, 0x2e, {0x0f, 0x88, 0x00, 0x02, 0x00, 0x00});
    putUid(code, 0x234, 0x03, uid);
    const auto found = findNatives(code);
    CHECK_EQUAL(found.size(), 1U);
    CHECK_EQUAL(found[0].start, 0x20U);
}

TEST(findsOneWithoutAFrame) {
    Code code(0x100, 0xcc);
    put(code, 0x30, {0x83, 0x7f, 0x10, 0x00, 0x78, 0x20});
    putUid(code, 0x56, 0x07, uid);
    const auto found = findNatives(code);
    CHECK_EQUAL(found.size(), 1U);
    CHECK_EQUAL(found[0].start, 0x30U);
}

TEST(doesNotGuess) {
    Code code = realHandler();
    code[0xdf + 3] = 0x90; /* the code there does not write a uid */
    CHECK(findNatives(code).empty());

    code = realHandler();
    code[0x40] = 0x90; /* no start in reach */
    CHECK(findNatives(code).empty());

    code = realHandler();
    code[0x63] = 0x80; /* jumps to before the code */
    CHECK(findNatives(code).empty());

    /* Cut off anywhere, it must not read past the end. */
    const Code whole = realHandler();
    for (size_t size = 0; size < whole.size(); size++) {
        CHECK(findNatives(Code(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(size))).size() <= 1);
    }
}
