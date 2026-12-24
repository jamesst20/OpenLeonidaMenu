#include "check.hpp"

#include "core/shared.hpp"

#include <memory>

using namespace ol;

namespace {

std::unique_ptr<SharedBlock> makeBlock() {
    auto block = std::make_unique<SharedBlock>();
    block->magic = SharedBlock::expectedMagic;
    return block;
}

} // namespace

TEST(keepsTheLastLogLines) {
    const auto block = makeBlock();
    block->log("first");
    block->log("second");
    CHECK_EQUAL(uint32_t{block->logTail}, 2);
    CHECK_EQUAL(block->logLines[0], "first");
    CHECK_EQUAL(block->logLines[1], "second");

    for (int32_t i = 0; i < SharedBlock::logLineCount; i++) {
        block->log("next");
    }
    CHECK_EQUAL(uint32_t{block->logTail}, 2 + SharedBlock::logLineCount);
    CHECK_EQUAL(block->logLines[0], "next");
}

TEST(handsOverSettings) {
    const auto block = makeBlock();
    const std::string_view text = "fps=1\n";
    block->saveSettings(text.data(), text.size());
    CHECK_EQUAL(uint32_t{block->settingsSequence}, 2);
    CHECK_EQUAL(std::string_view(block->settings, block->settingsLength), text);
}

TEST(ignoresABlockThatIsNotSetUp) {
    const auto block = std::make_unique<SharedBlock>();
    block->log("ignored");
    block->saveSettings("a=1", 3);
    CHECK_EQUAL(uint32_t{block->logTail}, 0);
    CHECK_EQUAL(uint32_t{block->settingsSequence}, 0);
}
