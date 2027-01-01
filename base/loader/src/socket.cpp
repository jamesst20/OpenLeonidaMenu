#include "ol_loader/socket.hpp"

#include <cerrno>

#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace ol::loader {

#ifdef SO_NOSIGPIPE
const int sendFlags = 0;
#else
const int sendFlags = MSG_NOSIGNAL;
#endif

Socket::~Socket() {
    if (file_ >= 0) {
        close(file_);
    }
}

bool hasToWait() {
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
}

bool prepare(const Socket &socket) {
    const int roomToSend = 0x40000; /* so that a picture needs only a few polls; less is fine too */
    setsockopt(socket.file(), SOL_SOCKET, SO_SNDBUF, &roomToSend, sizeof roomToSend);
#ifdef SO_NOSIGPIPE
    const int on = 1;
    if (setsockopt(socket.file(), SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on) != 0) {
        return false;
    }
#endif
    return fcntl(socket.file(), F_SETFL, O_NONBLOCK) == 0;
}

Socket listenOn(uint16_t port) {
    constexpr int mostWaitingToConnect = 8;
    const int on = 1;
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    Socket listener(socket(AF_INET, SOCK_STREAM, 0));
    const bool isOpen = listener && prepare(listener) &&
                        setsockopt(listener.file(), SOL_SOCKET, SO_REUSEADDR, &on, sizeof on) == 0 &&
                        bind(listener.file(), reinterpret_cast<const sockaddr *>(&address), sizeof address) == 0 &&
                        listen(listener.file(), mostWaitingToConnect) == 0;
    return isOpen ? std::move(listener) : Socket();
}

Socket acceptFrom(Socket &listener) {
    while (listener) {
        Socket socket(accept(listener.file(), nullptr, nullptr));
        if (!socket) {
            if (!hasToWait() && errno != ECONNABORTED) {
                listener = Socket();
            }
            break;
        }
        if (prepare(socket)) {
            return socket;
        }
    }
    return {};
}

Socket connectTo(uint16_t port) {
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    Socket connection(socket(AF_INET, SOCK_STREAM, 0));
#ifdef SO_NOSIGPIPE
    const int on = 1;
    if (connection) {
        setsockopt(connection.file(), SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
    }
#endif
    const bool isOpen =
        connection && connect(connection.file(), reinterpret_cast<const sockaddr *>(&address), sizeof address) == 0;
    return isOpen ? std::move(connection) : Socket();
}

uint16_t portOf(const Socket &listener) {
    sockaddr_in address = {};
    socklen_t size = sizeof address;
    const bool isKnown = listener && getsockname(listener.file(), reinterpret_cast<sockaddr *>(&address), &size) == 0;
    return isKnown ? ntohs(address.sin_port) : 0;
}

} // namespace ol::loader
