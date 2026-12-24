#include "ol/code_hook.hpp"

#include "core/host.hpp"
#include "ol/log.hpp"

namespace ol {

namespace {

using Request = CodeHookBox::Request;
using State = CodeHookBox::State;

/* The one for this place, or a free one, or nullptr when all are in use. */
Request *requestFor(uint64_t place) {
    for (Request &request : host()->shared->codeHooks.requests) {
        if (request.state == State::Free || request.place == place) {
            return &request;
        }
    }
    return nullptr;
}

} // namespace

void CodeHook::install() const {
    static_assert(sizeof code_ == CodeHookBox::mostCode);
    if (!place_.isKnown()) {
        return;
    }
    Request *const request = requestFor(place_.get());
    if (!request) {
        static bool isTold;
        if (!isTold) {
            log("[ol] too many hooks in the code of the game");
        }
        isTold = true;
        return;
    }
    if (request->state != State::Free) {
        return;
    }
    request->place = place_.get();
    request->routine = reinterpret_cast<uint64_t>(routine_);
    request->codeSize = codeSize_;
    for (uint32_t i = 0; i < codeSize_; i++) {
        request->code[i] = code_[i];
    }
    State asked = State::Asked;
    __atomic_store(&request->state, &asked, __ATOMIC_RELEASE);
}

bool CodeHook::isInstalled() const {
    const Request *const request = place_.isKnown() ? requestFor(place_.get()) : nullptr;
    if (!request) {
        return false;
    }
    State state;
    __atomic_load(&request->state, &state, __ATOMIC_ACQUIRE);
    return state == State::Installed && request->place == place_.get();
}

} // namespace ol
