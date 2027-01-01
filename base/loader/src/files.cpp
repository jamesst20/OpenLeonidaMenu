#include "ol_loader/files.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <memory>

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

namespace ol::loader {

namespace {

struct CloseFile {
    void operator()(FILE *file) const { std::fclose(file); }
};

using File = std::unique_ptr<FILE, CloseFile>;

bool isFolder(const std::string &path) {
    struct stat status = {};
    return stat(path.c_str(), &status) == 0 && S_ISDIR(status.st_mode);
}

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

std::optional<std::string> readSmallFile(const std::string &path, off_t most) {
    struct stat status = {};
    if (stat(path.c_str(), &status) != 0 || !S_ISREG(status.st_mode) || status.st_size > most) {
        return std::nullopt;
    }
    return readFile(path.c_str());
}

bool replaceFile(const std::string &path, std::string_view text) {
    const std::string next = path + ".new";
    File file(std::fopen(next.c_str(), "wb"));
    if (!file) {
        return false;
    }
    /* Without fsync() the file may be empty after the console went down. */
    const bool isWritten = std::fwrite(text.data(), 1, text.size(), file.get()) == text.size() &&
                           std::fflush(file.get()) == 0 && fsync(fileno(file.get())) == 0;
    return std::fclose(file.release()) == 0 && isWritten && std::rename(next.c_str(), path.c_str()) == 0;
}

bool comesBefore(std::string_view a, std::string_view b) {
    return std::ranges::lexicographical_compare(a, b, [](char x, char y) {
        return std::tolower(static_cast<uint8_t>(x)) < std::tolower(static_cast<uint8_t>(y));
    });
}

bool isUsableName(std::string_view name, size_t room) {
    const auto isControl = [](char letter) { return std::iscntrl(static_cast<uint8_t>(letter)) != 0; };
    return !name.empty() && name.size() < room && !name.starts_with(' ') && !name.ends_with(' ') &&
           std::ranges::none_of(name, isControl);
}

std::vector<std::string> namesIn(const std::string &folder) {
    std::vector<std::string> names;
    if (DIR *const directory = opendir(folder.c_str())) {
        while (const dirent *const entry = readdir(directory)) {
            if (entry->d_name[0] != '.') {
                names.emplace_back(entry->d_name);
            }
        }
        closedir(directory);
    }
    std::ranges::sort(names, comesBefore);
    return names;
}

std::vector<std::string> foldersIn(const std::string &folder) {
    std::vector<std::string> names = namesIn(folder);
    std::erase_if(names, [&](const std::string &name) { return !isFolder(folder + "/" + name); });
    return names;
}

} // namespace ol::loader
