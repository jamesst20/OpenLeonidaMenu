#include "vehicle/special_request.hpp"

using namespace ol;

namespace {

/* An instruction of the scripts is two bytes, and what it needs comes behind it, each byte disguised in its own way. */

/* After the search for the exact item: go on when there is one, or else return. The search for a related one comes
 * right behind, so it is enough to do nothing instead of returning. */
constexpr uint8_t lookup[] = {0xd7, 0x32, 0xb1, 0x50, 0x62, 0x93, 0xbf, 0x19, 0xb7, 0x40, 0x0f, 0xad, 0xc4};
constexpr uint32_t lookupReturn = 3;
constexpr uint8_t doReturn[] = {0x50, 0x62};
constexpr uint8_t doNothing[] = {0x00, 0x00};

/* The loop over the parts starts with a jump to its condition. Now it jumps over the loop and the plate, to where the
 * script goes on with an empty list. */
constexpr uint8_t parts[] = {
    0x7b, 0xe1, 0x0e, 0xdd, 0x0b, 0x7b, 0xe1, 0x75, 0x69, 0x19, 0x89, 0x01, 0xd9, 0x0e, 0x5e, 0xfa, 0x63,
};
constexpr uint32_t partsJump = 10;
constexpr uint8_t toCondition = 0x89; /* 28 bytes on */
constexpr uint8_t behindPlate = 0xf1; /* 100 bytes on */

/* What is there: without the plate of its own, the vehicle gets a new one. */
constexpr uint32_t plateDistance = 0x6e;
constexpr uint8_t plate[] = {0x3d, 0x84, 0xa4, 0xd7, 0x32, 0x77, 0xf6, 0xc2, 0x9a, 0xf4, 0xb2, 0xfc, 0x7b, 0xe1, 0x44};

bool isThere(uintptr_t address, List<const uint8_t> expected) {
    uint8_t now[sizeof parts];
    const auto size = static_cast<size_t>(expected.size());
    return memory::readBytes(address, now, size) && __builtin_memcmp(now, expected.begin(), size) == 0;
}

uintptr_t lookupIn(uintptr_t code) {
    return code + menu::values::garageLookup.get();
}

uintptr_t partsIn(uintptr_t code) {
    return code + menu::values::garageParts.get();
}

} // namespace

bool SpecialRequest::isPossible(uintptr_t code) {
    return code != 0 && areKnown(needs<specialRequestNeeds>) && isThere(lookupIn(code), lookup) &&
           isThere(partsIn(code), parts) && isThere(partsIn(code) + plateDistance, plate);
}

SpecialRequest::SpecialRequest(uintptr_t code, bool withParts) : code_(isPossible(code) ? code : 0) {
    if (code_ == 0) {
        return;
    }
    memory::writeBytes(lookupIn(code_) + lookupReturn, doNothing, sizeof doNothing);
    if (!withParts) {
        memory::write<uint8_t>(partsIn(code_) + partsJump, behindPlate);
    }
}

SpecialRequest::~SpecialRequest() {
    if (code_ != 0) {
        memory::writeBytes(lookupIn(code_) + lookupReturn, doReturn, sizeof doReturn);
        memory::write<uint8_t>(partsIn(code_) + partsJump, toCondition);
    }
}
