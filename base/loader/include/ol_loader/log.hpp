#pragma once

#include <string>

#include "ol/text.hpp"

namespace ol::loader {

namespace detail {

template <typename T> const T &asText(const T &part) {
    return part;
}

inline const char *asText(const std::string &part) {
    return part.c_str();
}

void logLine(const char *line);
void showNotification(const char *message);

} // namespace detail

/*
 * Writes a line to klog and to loader.log in the menu's data folder. The loader has no console, so
 * the log file is read back over FTP or the payload manager when testing.
 *
 *     log("map: core at ", Hex{address}, ", settings ", size, " bytes");
 */
template <typename... Parts> void log(const Parts &...parts) {
    char line[512];
    TextWriter(line).append(detail::asText(parts)..., "");
    detail::logLine(line);
}

/* Shows a notification of the console under the name of the menu, over any game or app. */
template <typename... Parts> void notify(const Parts &...parts) {
    char message[512];
    TextWriter(message).append(detail::asText(parts)..., "");
    detail::showNotification(message);
}

} // namespace ol::loader
