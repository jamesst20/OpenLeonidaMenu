#include "check.hpp"

#include "ol_loader/stub.hpp"

/* The trampolines, byte for byte as they are known to work in the game. The two addresses are easy to find in them. */

using namespace ol::loader;

namespace {

constexpr uint64_t first = 0x1122334455667788;
constexpr uint64_t second = 0x99aabbccddeeff00;

std::string hex(const MachineCode &code) {
    std::string text;
    for (const uint8_t byte : code) {
        text += "0123456789abcdef"[byte >> 4];
        text += "0123456789abcdef"[byte & 0xf];
    }
    return text;
}

} // namespace

TEST(theFrameTrampoline) {
    CHECK_EQUAL(hex(frameTrampoline(first, second)), "4883ec0848b8"
                                                     "8877665544332211"
                                                     "ffd048b8"
                                                     "00ffeeddccbbaa99"
                                                     "ffd04883c408c3");
}

TEST(thePadTrampoline) {
    CHECK_EQUAL(hex(padTrampoline(first, second)),
                "53415441554189fc4889f348b8"
                "8877665544332211"
                "ffd04189c585c0753c8b3b0fb6730483ee800fb6530583ea800fb64b0683e980440fb643074183e8804589e148b8"
                "00ffeeddccbbaa99"
                "ffd089c1f7d1210b48c1e8208943044489e8415d415c5bc3");
}

TEST(theRenderTrampoline) {
    CHECK_EQUAL(hex(renderTrampoline(first, second)), "5341544883ec084889fb48b8"
                                                      "8877665544332211"
                                                      "ffd04989c44889df48b8"
                                                      "00ffeeddccbbaa99"
                                                      "ffd04c89e04883c408415c5bc3");
}

TEST(theImageTrampoline) {
    CHECK_EQUAL(hex(imageTrampoline(first, second)),
                "4883ec3848893c244889742408488954241048894c24184c894424204c894c242848b8"
                "00ffeeddccbbaa99"
                "ffd04885c07529488b3c24488b742408488b542410488b4c24184c8b4424204c8b4c242848b8"
                "8877665544332211"
                "ffd04883c438c3");
}

TEST(theSoundTrampoline) {
    CHECK_EQUAL(hex(soundTrampoline(first, second)), "5341544883ec084889fb48b8"
                                                     "8877665544332211"
                                                     "ffd04989c44889df0fb6f048b8"
                                                     "00ffeeddccbbaa99"
                                                     "ffd04c89e04883c408415c5bc3");
}

TEST(theCodeTrampoline) {
    constexpr uint8_t replaced[] = {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57};
    const std::string restored = "415f415e415d415c415b415a415941585f5e5d5b5a59589d488da42480000000";
    CHECK_EQUAL(hex(codeTrampoline(first, replaced, second)),
                "488d6424809c50515253555657415041514152415341544155415641574889e34889e74883e4f04881ec00020000"
                "480fae0424fc48b8"
                "8877665544332211"
                "ffd0480fae0c244889dc84c07521" +
                    restored + "c3" + restored +
                    "554889e54157"
                    "ff2500000000"
                    "00ffeeddccbbaa99");
}

TEST(theSharedMemoryStub) {
    constexpr SharedMemoryCalls calls = {.open = first, .map = second, .close = 0x0102030405060708};
    CHECK_EQUAL(hex(sharedMemoryStub(calls, {"/ol_mem"}, 0x14000000, 0x18a000, second)),
                "53575652"
                "48b82f6f6c5f6d656d00504889e7be0200000031d2"
                "48b88877665544332211ffd0"
                "85c07846"
                "89c348bf0000001400000000be00a01800ba03000000b9910000004189d84531c9"
                "48b800ffeeddccbbaa99ffd0"
                "483d00f0ffff7303488900"
                "89df48b80807060504030201ffd0"
                "4883c4085a5e5f5b"
                "48b800ffeeddccbbaa99ffe0");
}
