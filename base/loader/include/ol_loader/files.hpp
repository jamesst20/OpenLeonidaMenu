#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace ol::loader {

std::optional<std::string> readFile(const char *path);

/* Goes through a second file, so that a write that is cut off leaves the old one alone. */
bool replaceFile(const std::string &path, std::string_view text);

} // namespace ol::loader
