#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>

#include "core/api_box.hpp"
#include "ol/trace.hpp"
#include "ol_loader/http_server.hpp"
#include "ol_loader/process.hpp"

namespace ol::loader {

/*
 * Lets other programs use the menu over the local network, while the player allows it. base/docs/HTTP_API.md lists the
 * requests. The core does what they ask, through the ApiBox in the game.
 */
class MenuApi {
  public:
    static constexpr uint16_t usualPort = 8114;
    static constexpr std::chrono::milliseconds usualPatience{2000};

    /* The core does not run in the pause menu, so a request that waits longer than `patience` is given up. */
    MenuApi(const Process &process, uint64_t box, uint16_t port = usualPort,
            std::chrono::milliseconds patience = usualPatience);

    /* Never waits. Call it often, as every answer needs it. */
    void poll();

#if OL_TRACE >= 1
    /* Where the core keeps what it changed in the game: the TraceBox, which only a build with TRACE has. */
    void passTraceFrom(uint64_t box) { traceBox_ = box; }
#endif

    /* 0 while it is closed. */
    [[nodiscard]] uint16_t port() const { return server_ ? server_->port() : 0; }

  private:
    using Clock = std::chrono::steady_clock;

    /* A request for the core. The one without a ticket is ours, to tell all listeners about the menu. */
    struct Job {
        uint32_t ticket = 0;
        ApiBox::Request request = {};
    };

    void openOrClose();
    std::optional<HttpAnswer> handle(const HttpRequest &request);
    HttpAnswer info() const;
    std::optional<HttpAnswer> enqueue(uint32_t ticket, const ApiBox::Request &request);
    void askNext();
    void takeAnswer();
    void finish(const HttpAnswer &answer);
    void passEvents();
#if OL_TRACE >= 1
    void passTrace();
#endif

    [[nodiscard]] uint32_t readNumber(size_t place) const;
    template <typename T> bool write(size_t place, const T &value) const;

    Process process_;
    uint64_t box_;
    uint16_t port_;
    std::chrono::milliseconds patience_;
    std::optional<HttpServer> server_;
    std::deque<Job> jobs_; /* the first one is with the core when `asked_` is not answered yet */
    bool isAsking_ = false;
    bool wantsMenu_ = false; /* the listeners have to hear what the menu looks like now */
    Clock::time_point deadline_;
    uint32_t asked_ = 0;
    uint32_t eventsRead_ = 0;
#if OL_TRACE >= 1
    uint64_t traceBox_ = 0;
    uint32_t traceRead_ = 0;
    uint32_t traceMissed_ = 0;
#endif
    uint32_t listeners_ = 0;
};

} // namespace ol::loader
