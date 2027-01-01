#include "ol_loader/companion.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>

#include <fcntl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "ol_loader/files.hpp"
#include "ol_loader/inflate.hpp"
#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

/* Before the text of each message, both ways. */
struct Head {
    uint32_t kind;
    uint32_t size;
};

bool sendAll(const Socket &socket, std::span<const uint8_t> bytes) {
    while (!bytes.empty()) {
        const ssize_t size = ::send(socket.file(), bytes.data(), bytes.size(), sendFlags);
        if (size <= 0) {
            return false;
        }
        bytes = bytes.subspan(static_cast<size_t>(size));
    }
    return true;
}

void setPatience(const Socket &socket) {
    const timeval patience = {.tv_sec = 5, .tv_usec = 0};
    setsockopt(socket.file(), SOL_SOCKET, SO_SNDTIMEO, &patience, sizeof patience);
    setsockopt(socket.file(), SOL_SOCKET, SO_RCVTIMEO, &patience, sizeof patience);
}

} // namespace

std::optional<std::vector<uint8_t>> unpackCompanion(std::span<const uint8_t> packed) {
    constexpr uint64_t most = uint64_t{64} << 20U;
    uint64_t size = 0;
    if (packed.size() <= sizeof size) {
        return std::nullopt;
    }
    std::memcpy(&size, packed.data(), sizeof size);
    if (size == 0 || size > most) {
        return std::nullopt;
    }
    std::vector<uint8_t> program(size);
    return inflate(packed.subspan(sizeof size), program) ? std::optional(std::move(program)) : std::nullopt;
}

/* --- Starting it ----------------------------------------------------------------------------- */

Socket CompanionStart::connect() const {
    return isThere() ? connectTo(ports_.companion) : Socket();
}

void CompanionStart::start() {
    constexpr size_t stackSize = size_t{256} * 1024;
    constexpr std::chrono::seconds usualStart{15};
    const bool isOnItsWay = isRunning_ && result_.load(std::memory_order_acquire) == Result::Pending;
    if (!isThere() || isOnItsWay || (startedAt_ && Clock::now() - *startedAt_ < usualStart)) {
        return;
    }
    join();
    startedAt_ = Clock::now();
    pthread_attr_t options;
    if (pthread_attr_init(&options) != 0) {
        return;
    }
    pthread_attr_setstacksize(&options, stackSize);
    result_.store(Result::Pending, std::memory_order_relaxed);
    const int error = pthread_create(&thread_, &options, run, this);
    pthread_attr_destroy(&options);
    isRunning_ = error == 0;
    if (isRunning_) {
        log("companion: starting it");
    } else {
        log("companion: no thread to start it, error ", error);
    }
}

void *CompanionStart::run(void *self) {
    auto &companion = *static_cast<CompanionStart *>(self);
    companion.result_.store(companion.send(), std::memory_order_release);
    return nullptr;
}

CompanionStart::Result CompanionStart::send() const {
    const std::optional<std::vector<uint8_t>> program = unpackCompanion(packed_);
    if (!program) {
        return Result::Damaged;
    }
    const Socket elfLoader = connectTo(ports_.elfLoader);
    if (!elfLoader) {
        return Result::NoLoader;
    }
    setPatience(elfLoader);
    if (!sendAll(elfLoader, *program) || shutdown(elfLoader.file(), SHUT_WR) != 0) {
        return Result::NoLoader;
    }
    /* It has all of it once there is a first word from the program, or the end. */
    char answer = 0;
    static_cast<void>(recv(elfLoader.file(), &answer, 1, 0));
    return Result::Sent;
}

void CompanionStart::join() {
    if (!isRunning_) {
        return;
    }
    pthread_join(thread_, nullptr);
    isRunning_ = false;
    if (result_ == Result::Damaged) {
        log("companion: it is damaged in this payload");
    } else if (result_ == Result::NoLoader) {
        log("companion: the ELF loader at port ", ports_.elfLoader, " did not take it");
    }
}

/* --- Passing messages on --------------------------------------------------------------------- */

void CompanionLink::poll() {
    if (!companion_.isThere()) {
        return;
    }
    follow(process_.read<CompanionBox::Wish>(box_ + offsetof(CompanionBox, wish)).value_or(wish_));
    if (wish_ == CompanionBox::Wish::Yes) {
        if (!socket_) {
            connect();
        }
        receive();
        deliver();
        send();
    }
    tell();
}

/* At first the core has not read its settings yet, so nothing changes until it says something. */
void CompanionLink::follow(CompanionBox::Wish wish) {
    if (wish == wish_) {
        return;
    }
    wish_ = wish;
    if (wish == CompanionBox::Wish::Yes) {
        if (!replaceFile(marker_, "")) {
            log("companion: could not write ", marker_);
        }
        wasConnected_ = false;
        wishedAt_ = Clock::now();
        triedAt_ = {};
    } else {
        unlink(marker_.c_str());
        lose();
    }
}

/* One that ended is not started again, as it may do so each time. */
void CompanionLink::connect() {
    constexpr std::chrono::milliseconds pause{500};
    const Clock::time_point now = Clock::now();
    const bool isFirst = triedAt_ == Clock::time_point();
    if (wasConnected_ || (!isFirst && now - triedAt_ < pause)) {
        return;
    }
    triedAt_ = now;
    socket_ = companion_.connect();
    if (socket_ && prepare(socket_)) {
        log("companion: connected");
        wasConnected_ = true;
        return;
    }
    socket_ = Socket();
    if (isFirst) {
        companion_.start();
    }
}

void CompanionLink::lose() {
    if (socket_) {
        log("companion: the connection is over");
    }
    socket_ = Socket();
    in_.clear();
    out_.clear();
}

/* No more than one message waits here: the rest stays on the way until the core has read this one. */
void CompanionLink::receive() {
    constexpr size_t most = sizeof(Head) + CompanionBox::mostFromIt;
    while (socket_ && in_.size() < most) {
        const size_t before = in_.size();
        in_.resize(most);
        const ssize_t size = recv(socket_.file(), in_.data() + before, most - before, 0);
        in_.resize(before + static_cast<size_t>(std::max<ssize_t>(size, 0)));
        if (size < 0 && hasToWait()) {
            return;
        }
        if (size <= 0) {
            lose();
        }
    }
}

void CompanionLink::deliver() {
    Head head = {};
    if (in_.size() < sizeof head ||
        process_.read<uint32_t>(box_ + offsetof(CompanionBox, read)).value_or(delivered_ - 1) != delivered_) {
        return;
    }
    std::memcpy(&head, in_.data(), sizeof head);
    if (head.size > CompanionBox::mostFromIt) {
        log("companion: a message of ", head.size, " bytes is too long");
        lose();
        return;
    }
    const size_t whole = sizeof head + head.size;
    if (in_.size() < whole) {
        return;
    }
    std::vector<uint8_t> text(in_.begin() + sizeof head, in_.begin() + static_cast<ptrdiff_t>(whole));
    text.push_back(0);
    write(offsetof(CompanionBox, fromIt.kind), head.kind);
    write(offsetof(CompanionBox, fromIt.size), head.size);
    if (process_.write(box_ + offsetof(CompanionBox, fromIt.text), text)) {
        in_.erase(in_.begin(), in_.begin() + static_cast<ptrdiff_t>(whole));
        delivered_++;
        write(offsetof(CompanionBox, fromIt.number), delivered_);
    }
}

void CompanionLink::send() {
    const uint32_t number = process_.read<uint32_t>(box_ + offsetof(CompanionBox, toIt.number)).value_or(taken_);
    if (socket_ && out_.empty() && number != taken_) {
        const auto head = process_.read<Head>(box_ + offsetof(CompanionBox, toIt.kind));
        if (!head || head->size > CompanionBox::mostToIt) {
            return;
        }
        out_.resize(sizeof *head + head->size);
        std::memcpy(out_.data(), &*head, sizeof *head);
        if (!process_.readBytes(box_ + offsetof(CompanionBox, toIt.text), std::span(out_).subspan(sizeof *head))) {
            out_.clear();
            return;
        }
        taken_ = number;
        write(offsetof(CompanionBox, passedOn), taken_);
    }
    if (!socket_ || out_.empty()) {
        return;
    }
    const ssize_t size = ::send(socket_.file(), out_.data(), out_.size(), sendFlags);
    if (size > 0) {
        out_.erase(out_.begin(), out_.begin() + size);
    } else if (!hasToWait()) {
        lose();
    }
}

void CompanionLink::tell() {
    using State = CompanionBox::State;
    State state = State::Off;
    if (socket_) {
        state = State::Connected;
    } else if (wish_ == CompanionBox::Wish::Yes) {
        const bool isLate = wasConnected_ || Clock::now() - wishedAt_ >= patience_;
        state = isLate ? State::Failed : State::Starting;
    }
    if (state != told_) {
        told_ = state;
        write(offsetof(CompanionBox, isThere), uint32_t{1});
        write(offsetof(CompanionBox, state), state);
    }
}

} // namespace ol::loader
