#include "ol_loader/code_hooks.hpp"

#include <algorithm>

#include "ol_loader/log.hpp"
#include "ol_loader/stub.hpp"
#include "ol_loader/verify.hpp"

namespace ol::loader {

void CodeHooks::poll() const {
    const auto box = process_.read<CodeHookBox>(box_);
    if (!box) {
        return;
    }
    for (size_t i = 0; i < std::size(box->requests); i++) {
        using State = CodeHookBox::State;
        const CodeHookBox::Request &request = box->requests[i];
        if (request.state != State::Asked) {
            continue;
        }
        const State state = install(request, room_ + (i * trampolineSize)) ? State::Installed : State::Refused;
        const size_t place =
            offsetof(CodeHookBox, requests) + (i * sizeof request) + offsetof(CodeHookBox::Request, state);
        static_cast<void>(process_.write(box_ + place, bytesOf(state)));
    }
}

void CodeHooks::refuse() const {
    using State = CodeHookBox::State;
    const auto box = process_.read<CodeHookBox>(box_);
    for (size_t i = 0; box && i < std::size(box->requests); i++) {
        if (box->requests[i].state == State::Asked) {
            const size_t place = offsetof(CodeHookBox, requests) + (i * sizeof(CodeHookBox::Request)) +
                                 offsetof(CodeHookBox::Request, state);
            static_cast<void>(process_.write(box_ + place, bytesOf(State::Refused)));
            log("hooks: this copy of the game does not allow the hook at ", Hex{box->requests[i].place});
        }
    }
}

bool CodeHooks::install(const CodeHookBox::Request &request, uint64_t trampoline) const {
    const Bytes expected(request.code, std::min<size_t>(request.codeSize, CodeHookBox::mostCode));
    std::vector<uint8_t> now(expected.size());
    if (expected.size() < sizeof(CallCode) || !process_.readBytes(request.place, now) ||
        !std::ranges::equal(now, expected)) {
        log("hooks: the code at ", Hex{request.place}, " is not the expected one");
        return false;
    }
    const MachineCode code = codeTrampoline(request.routine, expected, request.place + expected.size());
    if (code.size() > trampolineSize || !isReachable(request.place, trampoline) ||
        !process_.writeVerified(trampoline, code) ||
        !process_.patch(request.place, bytesOf(encodeJump(request.place, trampoline)))) {
        log("hooks: could not change the code at ", Hex{request.place});
        return false;
    }
    log("hooks: the code at ", Hex{request.place}, " goes through the menu");
    return true;
}

} // namespace ol::loader
