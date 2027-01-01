#pragma once

#include <cstdint>
#include <utility>

namespace ol::loader {

/* Closes itself. */
class Socket {
  public:
    Socket() = default;
    explicit Socket(int file) : file_(file) {}
    Socket(Socket &&other) noexcept : file_(std::exchange(other.file_, -1)) {}
    Socket &operator=(Socket &&other) noexcept {
        std::swap(file_, other.file_);
        return *this;
    }
    Socket(const Socket &) = delete;
    Socket &operator=(const Socket &) = delete;
    ~Socket();

    [[nodiscard]] int file() const { return file_; }
    explicit operator bool() const { return file_ >= 0; }

  private:
    int file_ = -1;
};

/* Linux, where the tests may run, has this for each call instead of for the socket. */
extern const int sendFlags;

/* After a call that failed: whether it may work later. */
bool hasToWait();

/* It never waits, and a lost connection is an error instead of a signal, which would end the loader. */
bool prepare(const Socket &socket);

/* For the whole local network. With port 0 the system picks one. An empty socket when the port is in use. */
Socket listenOn(uint16_t port);

/* The next program that connects, or an empty socket. Closes a listener that broke, such as in rest mode. */
Socket acceptFrom(Socket &listener);

/* To a program on this console, or an empty socket when none listens there. It still waits. */
Socket connectTo(uint16_t port);

/* 0 for an empty socket. */
uint16_t portOf(const Socket &listener);

} // namespace ol::loader
