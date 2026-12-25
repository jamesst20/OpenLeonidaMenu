#include "check.hpp"

#include "ol_loader/stub.hpp"

#include <algorithm>
#include <vector>

#include <sys/mman.h>

/* The trampoline that gives the menu its frames from the controller, run for real. */

#ifdef __x86_64__

using namespace ol::loader;

namespace {

std::vector<int> order;
uint64_t player;

int readPad(int /*handle*/, uint32_t *state) {
    order.push_back(1);
    state[0] = 0xff;
    return 0;
}

int failToReadPad(int /*handle*/, uint32_t * /*state*/) {
    order.push_back(1);
    return -5;
}

uint64_t corePad(uint32_t held, int /*x*/, int /*y*/, int /*rightX*/, int /*rightY*/) {
    order.push_back(2);
    return (held & 0x0f) | (0x8080ULL << 32);
}

void enterLock(uint64_t *lock) {
    order.push_back(static_cast<int>(*lock));
}

void tick() {
    order.push_back(4);
}

template <typename Function> uint64_t addressOf(Function *function) {
    return reinterpret_cast<uint64_t>(function);
}

int callPad(uint64_t previous, uint32_t *state) {
    static uint64_t lock = 3;
    const FrameCalls frame = {.tick = addressOf(tick),
                              .lock = addressOf(&lock),
                              .lockEnter = addressOf(enterLock),
                              .lockLeave = addressOf(enterLock),
                              .player = addressOf(&player)};
    const MachineCode code = padTrampoline(previous, addressOf(corePad), &frame);
    void *const place = mmap(nullptr, code.size(), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    std::ranges::copy(code, static_cast<uint8_t *>(place));
    mprotect(place, code.size(), PROT_READ | PROT_EXEC);
    order.clear();
    const int result = reinterpret_cast<int (*)(int, uint32_t *)>(place)(1, state);
    munmap(place, code.size());
    return result;
}

} // namespace

TEST(theControllerGivesFramesWhileThereIsAPlayer) {
    uint32_t state[32] = {};
    player = 1;
    CHECK_EQUAL(callPad(addressOf(readPad), state), 0);
    CHECK(order == std::vector<int>({1, 2, 3, 4, 3}));
    CHECK_EQUAL(state[0], uint32_t{0xf0});

    CHECK_EQUAL(callPad(addressOf(failToReadPad), state), -5);
    CHECK(order == std::vector<int>({1, 3, 4, 3}));

    player = 0;
    CHECK_EQUAL(callPad(addressOf(readPad), state), 0);
    CHECK(order == std::vector<int>({1, 2}));
}

#endif
