#include "ol_loader/files.hpp"

#include <cstdio>
#include <memory>

namespace ol::loader {

namespace {

struct CloseFile {
    void operator()(FILE *file) const { std::fclose(file); }
};

using File = std::unique_ptr<FILE, CloseFile>;

} // namespace

std::optional<std::string> readFile(const char *path) {
    const File file(std::fopen(path, "rb"));
    if (!file) {
        return std::nullopt;
    }
    std::string text;
    char part[4096];
    while (const size_t size = std::fread(part, 1, sizeof part, file.get())) {
        text.append(part, size);
    }
    return text;
}

bool replaceFile(const std::string &path, std::string_view text) {
    const std::string next = path + ".new";
    File file(std::fopen(next.c_str(), "wb"));
    if (!file) {
        return false;
    }
    const bool isWritten = std::fwrite(text.data(), 1, text.size(), file.get()) == text.size();
    return std::fclose(file.release()) == 0 && isWritten && std::rename(next.c_str(), path.c_str()) == 0;
}

} // namespace ol::loader
