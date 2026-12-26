#include "ol_loader/builds.hpp"

namespace ol::loader {

bool Build::hasTitle(std::string_view title) const {
    for (const char *const *id = titleIds; *id; id++) {
        if (title == *id) {
            return true;
        }
    }
    return false;
}

uint64_t Build::entry(uint32_t index, uint64_t base) const {
    const bool isPlain =
        offsetEntries[static_cast<int32_t>(index)].kind == OffsetKind::Value || value[index] == unknownOffset;
    return isPlain ? value[index] : base + (value[index] - imageBase);
}

const Build *findBuild(std::string_view title, std::string_view version) {
    for (const Build &build : builds) {
        if (version == build.version && build.hasTitle(title)) {
            return &build;
        }
    }
    return nullptr;
}

std::optional<std::string> jsonString(std::string_view text, std::string_view key) {
    const std::string quoted = '"' + std::string(key) + '"';
    const size_t found = text.find(quoted);
    if (found == std::string_view::npos) {
        return std::nullopt;
    }
    const size_t start = text.find_first_not_of(" \t\r\n:", found + quoted.size());
    if (start == std::string_view::npos || text[start] != '"') {
        return std::nullopt;
    }
    const size_t end = text.find('"', start + 1);
    if (end == std::string_view::npos) {
        return std::nullopt;
    }
    return std::string(text.substr(start + 1, end - start - 1));
}

} // namespace ol::loader
