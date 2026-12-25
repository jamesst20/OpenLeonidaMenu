#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include <sys/types.h>

/*
 * System calls in another process, which kstuff offers. They let the loader get memory in the game without changing any
 * of its code. Pointers in the arguments, such as names, are in this program.
 */

namespace ol::loader::kstuff {

/* The console maps, protects and wires memory in pages of this size. */
inline constexpr size_t pageSize = 0x4000;

constexpr size_t wholePages(size_t size) {
    return (size + pageSize - 1) / pageSize * pageSize;
}

/* Whether kstuff is loaded and answers for this program itself. */
bool isAvailable();

/* New memory in the process that can be read and written, all zeros and wired. */
std::optional<uint64_t> allocate(pid_t process, size_t size);

/* What allocate() returned, or a part of it. */
bool release(pid_t process, uint64_t address, size_t size);

/* mprotect in the process. It splits a mapping when only a part changes. */
bool protect(pid_t process, uint64_t address, size_t size, int protection);

/* Wires pages, which also makes a copy of their own of those that come from a file. */
bool wire(pid_t process, uint64_t address, size_t size);

/* Memory that this program shares with others. It stays with those that map it. */
class SharedMemory {
  public:
    static std::optional<SharedMemory> create(size_t size);

    [[nodiscard]] uint8_t *data() const { return data_; }
    [[nodiscard]] size_t size() const { return size_; }

    /* Where it is in the other process. */
    [[nodiscard]] std::optional<uint64_t> mapInto(pid_t process) const;

    /* Nobody else can map it any more. */
    void unlinkName() const;

  private:
    SharedMemory(std::string name, uint8_t *data, size_t size) : name_(std::move(name)), data_(data), size_(size) {}

    std::string name_;
    uint8_t *data_;
    size_t size_;
};

} // namespace ol::loader::kstuff
