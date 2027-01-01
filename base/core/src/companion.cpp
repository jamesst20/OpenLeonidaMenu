#include "ol/companion.hpp"

#include "core/companion_box.hpp"
#include "core/host.hpp"
#include "core/shared.hpp"
#include "ol/memory.hpp"

namespace ol {

namespace {

static_assert(Companion::mostToIt == CompanionBox::mostToIt && Companion::mostFromIt == CompanionBox::mostFromIt);

CompanionBox &box() {
    return host()->shared->companion;
}

template <typename T> T load(const T &place) {
    T value;
    __atomic_load(&place, &value, __ATOMIC_ACQUIRE);
    return value;
}

template <typename T> void store(T &place, T value) {
    __atomic_store(&place, &value, __ATOMIC_RELEASE);
}

} // namespace

bool Companion::isThere() {
    return load(box().isThere) != 0;
}

void Companion::setWanted(bool isWanted) {
    store(box().wish, isWanted ? CompanionBox::Wish::Yes : CompanionBox::Wish::No);
}

Companion::State Companion::state() {
    switch (load(box().state)) {
    case CompanionBox::State::Starting:
        return State::Starting;
    case CompanionBox::State::Connected:
        return State::Connected;
    case CompanionBox::State::Failed:
        return State::Failed;
    case CompanionBox::State::Off:
        break;
    }
    return State::Off;
}

bool Companion::send(uint32_t kind, const char *text, int32_t size) {
    auto &message = box().toIt;
    if (size < 0 || size > mostToIt || load(box().passedOn) != message.number) {
        return false;
    }
    message.kind = kind;
    message.size = static_cast<uint32_t>(size);
    __builtin_memcpy(message.text, text, static_cast<size_t>(size));
    store(message.number, message.number + 1);
    return true;
}

const Companion::Message *Companion::next() {
    static Message message;
    store(box().read, box().shown);
    const auto &waiting = box().fromIt;
    const uint32_t number = load(waiting.number);
    if (number == box().shown) {
        return nullptr;
    }
    box().shown = number;
    message = {.kind = waiting.kind, .text = waiting.text, .size = static_cast<int32_t>(waiting.size)};
    return &message;
}

} // namespace ol
