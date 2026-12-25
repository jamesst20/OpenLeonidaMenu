#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <sys/types.h>

/*
 * The loader's window into the console and a running game: debugger rights, process lookup, memory
 * access through the system debugger, page protection and the functions of system libraries.
 *
 * On newer firmware, the code of a game can only be run: it can neither be read nor changed, and the debugger does not
 * write data either. Process::hidesCode tells, and then the loader has to do with the game's data.
 */

namespace ol::loader {

using Bytes = std::span<const uint8_t>;

/* The memory of a value, to write it into a process. */
template <typename T> Bytes bytesOf(const T &value) {
    return {reinterpret_cast<const uint8_t *>(&value), sizeof value};
}

/* A running process. Everything that can fail returns false, nothing or 0 when it does. */
class Process {
  public:
    static constexpr size_t pageSize = 0x1000;

    constexpr Process() = default;
    explicit constexpr Process(pid_t id) : id_(id) {}

    [[nodiscard]] pid_t id() const { return id_; }

    /* Whether it is gone or on its way out. */
    [[nodiscard]] bool isGone() const;

    /* Where its main module is mapped, or 0. */
    [[nodiscard]] uint64_t base() const;

    /* Finds out whether the code at an address can be read. Nothing is known about it when that fails. */
    void lookAtCode(uint64_t address);

    /* Whether its code can only be run. Then writes go through the physical memory. */
    [[nodiscard]] bool hidesCode() const { return hidesCode_; }

    bool readBytes(uint64_t address, std::span<uint8_t> out) const;

    template <typename T> [[nodiscard]] std::optional<T> read(uint64_t address) const {
        T value = {};
        if (!readBytes(address, {reinterpret_cast<uint8_t *>(&value), sizeof value})) {
            return std::nullopt;
        }
        return value;
    }

    /* 0 when it cannot be read. */
    [[nodiscard]] uint64_t readPointer(uint64_t address) const;

    [[nodiscard]] bool write(uint64_t address, Bytes bytes) const;

    /* Reads the bytes back to see that they arrived. */
    [[nodiscard]] bool writeVerified(uint64_t address, Bytes bytes) const;

    /* Changes a few bytes of the game's code or data, and checks that they arrived. Code pages cannot
     * be written as they are, so their protection is opened for the write if need be. */
    [[nodiscard]] bool patch(uint64_t address, Bytes bytes) const;

    /* Memory from mmap can be written but not run. This allows both. */
    [[nodiscard]] bool makeExecutable(uint64_t address, size_t size) const;

    /* For a process that hides its code: changes an address in its data, also where that is read-only, when it still is
     * the expected one. */
    [[nodiscard]] bool replacePointer(uint64_t address, uint64_t before, uint64_t after) const;

    /* The same: lets whole pages be read and run, but no longer written. */
    [[nodiscard]] bool makeRunnable(uint64_t address, size_t size) const;

    /* A part of its memory, by the protection that the system reports. */
    struct Mapping {
        uint64_t start;
        uint64_t end;
        int protection;
    };

    /* All of them in order, or none when that fails. */
    [[nodiscard]] std::vector<Mapping> mappings() const;

    /* From now on, reads and writes of this range of the game use memory that the loader has too. */
    static void useSharedMemory(uint64_t address, uint8_t *here, size_t size);

    /* A function of the system's own library, or 0. */
    [[nodiscard]] uint64_t systemFunction(const char *name) const;

    /* A function of another library by its name or, if that is not found, by its NID. */
    [[nodiscard]] uint64_t libraryFunction(const char *library, const char *name, const char *nid) const;

  private:
    [[nodiscard]] bool holds(uint64_t address, Bytes bytes) const;
    [[nodiscard]] bool patchOpened(uint64_t address, Bytes bytes) const;

    pid_t id_ = 0;
    bool hidesCode_ = false;
};

/* Raises this process to debugger authority for as long as it runs, so that it can access others. */
bool gainDebuggerRights();

struct RunningTitle {
    Process process;
    std::string title;
};

/* A running title whose id is in the list, which ends with nullptr. */
std::optional<RunningTitle> findRunningTitle(const char *const *titleIds);

/* Such as "01.003.001". */
std::optional<std::string> installedVersion(const std::string &title);

} // namespace ol::loader
