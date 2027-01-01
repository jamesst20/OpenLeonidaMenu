#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <pthread.h>

#include "core/companion_box.hpp"
#include "ol_loader/process.hpp"
#include "ol_loader/socket.hpp"

/* Another program that the menu brings along: base/docs/api/companion.md. It is a payload of its own, which the ELF
 * loader of the console starts, as it started this one. */

namespace ol::loader {

/* As base/tools/pack_companion.py writes it: the size of the program in 8 bytes, then the program as zlib data. Empty
 * for a menu without one. */
std::span<const uint8_t> packedCompanion();

/* Nothing when it is damaged. */
std::optional<std::vector<uint8_t>> unpackCompanion(std::span<const uint8_t> packed);

struct CompanionPorts {
    uint16_t elfLoader = 9021;
    uint16_t companion = 8116;
};

/* Has it started, on a thread of its own, as sending it takes a moment. The end of this object waits for the thread. */
class CompanionStart {
  public:
    explicit CompanionStart(std::span<const uint8_t> packed, CompanionPorts ports = {})
        : packed_(packed), ports_(ports) {}
    ~CompanionStart() { join(); }

    CompanionStart(const CompanionStart &) = delete;
    CompanionStart &operator=(const CompanionStart &) = delete;

    /* Whether the menu has one. */
    [[nodiscard]] bool isThere() const { return !packed_.empty(); }

    /* A new connection to it, or an empty socket while it does not run. */
    [[nodiscard]] Socket connect() const;

    /* Does nothing for some seconds after the last time, as it takes a moment to be there. Call it only when connect()
     * finds nothing, so that there is never a second one. */
    void start();

  private:
    using Clock = std::chrono::steady_clock;
    enum class Result : uint8_t { Pending, Sent, Damaged, NoLoader };

    static void *run(void *self);
    Result send() const;
    void join();

    std::span<const uint8_t> packed_;
    CompanionPorts ports_;
    pthread_t thread_ = {};
    bool isRunning_ = false; /* there is a thread to wait for */
    std::atomic<Result> result_ = Result::Pending;
    std::optional<Clock::time_point> startedAt_;
};

/* Follows what the core wants of it, and passes the messages on. */
class CompanionLink {
  public:
    static constexpr std::chrono::milliseconds usualPatience{20'000};

    /* The file `marker` is there while it is to be started with the menu. */
    CompanionLink(const Process &process, uint64_t box, CompanionStart &companion, std::string marker,
                  std::chrono::milliseconds patience = usualPatience)
        : process_(process), box_(box), companion_(companion), marker_(std::move(marker)), patience_(patience) {}

    void poll();

  private:
    using Clock = std::chrono::steady_clock;

    void follow(CompanionBox::Wish wish);
    void connect();
    void lose();
    void receive();
    void deliver();
    void send();
    void tell();

    template <typename T> void write(size_t place, const T &value) const {
        static_cast<void>(process_.write(box_ + place, bytesOf(value)));
    }

    Process process_;
    uint64_t box_;
    CompanionStart &companion_;
    std::string marker_;
    std::chrono::milliseconds patience_;

    CompanionBox::Wish wish_ = CompanionBox::Wish::Unsaid;
    Clock::time_point wishedAt_;
    Clock::time_point triedAt_;
    Socket socket_;
    std::vector<uint8_t> in_;
    std::vector<uint8_t> out_;
    uint32_t delivered_ = 0; /* the number of the last message that the core got */
    uint32_t taken_ = 0;     /* and of the last one from it */
    bool wasConnected_ = false;
    std::optional<CompanionBox::State> told_;
};

} // namespace ol::loader
