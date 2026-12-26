#include "ol_loader/system_memory.hpp"

#include <array>
#include <cstring>
#include <optional>

#include "ol_loader/log.hpp"

namespace ol::loader {

/* The `syscall` instruction in the system's getpid, if that looks as it always did; or 0. */
uint64_t findSystemCall(const Game &game) {
    constexpr std::array<uint8_t, 12> expected = {0x48, 0xc7, 0xc0, 0x14, 0, 0, 0, 0x49, 0x89, 0xca, 0x0f, 0x05};
    constexpr uint64_t place = 10;
    const uint64_t function = game.process.systemFunction("getpid");
    const auto bytes = function == 0 ? std::nullopt : game.process.read<std::array<uint8_t, expected.size()>>(function);
    if (!bytes || *bytes != expected) {
        log("getpid at ", Hex{function}, " is not as expected");
        return 0;
    }
    return function + place;
}

bool doesReturnAfter(const Game &game, uint64_t systemCall) {
    constexpr uint64_t instructionSize = 2;
    constexpr uint8_t ret = 0xc3;
    const auto next = game.process.read<std::array<uint8_t, 8>>(systemCall + instructionSize);
    if (!next) {
        return false;
    }
    const std::array<uint8_t, 8> &code = *next;
    /* An error may lead to another place first, which returns as well: `jb` with a short or a long way. */
    const bool isExpected = code[0] == ret || (code[0] == 0x72 && code[2] == ret) || (code[0] == 0x0f && code[1] == 0x82 && code[6] == ret);
    if (!isExpected) {
        uint64_t bytes = 0;
        std::memcpy(&bytes, code.data(), sizeof bytes);
        log("the code after the system call is not as expected: ", Hex{bytes});
    }
    return isExpected;
}

} // namespace ol::loader
