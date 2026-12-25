#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

/*
 * The page tables of a process, to write its data where the system's own functions fail. This needs neither the game
 * nor the console, so the tests can run it.
 *
 * A wrong access to physical memory takes the whole console down. Reading a page of code that can only be run does,
 * too. So nothing is read or written before the tables say that it is data, both for the process and for the kernel.
 */

namespace ol::loader {

/* The kernel's memory. Each function returns whether it worked. */
class KernelMemory {
  public:
    KernelMemory() = default;
    KernelMemory(const KernelMemory &) = delete;
    KernelMemory &operator=(const KernelMemory &) = delete;
    virtual ~KernelMemory() = default;

    virtual bool read(uint64_t address, std::span<uint8_t> out) = 0;
    virtual bool write(uint64_t address, std::span<const uint8_t> bytes) = 0;
};

/* Where the tables are. The kernel has all physical memory from `direct` on. */
struct AddressSpace {
    uint64_t direct = 0;
    uint64_t kernelTable = 0;  /* the physical address of the kernel's first table */
    uint64_t processTable = 0; /* and of the process's */
};

enum class WriteResult : uint8_t {
    Done,
    NotMapped,
    NotData, /* code, or something that the process may not write itself */
    TooLong, /* more than there is on the page */
    KernelRefuses,
    Different, /* the memory does not hold `now` */
    Failed,
};

/* Writes `bytes` over `now`, which was read in another way. Only when the same is there, it is the right place. */
WriteResult writeData(KernelMemory &memory, const AddressSpace &space, uint64_t address, std::span<const uint8_t> now,
                      std::span<const uint8_t> bytes);

/* The most that one call can write. */
inline constexpr size_t mostWritten = 0x1000;

} // namespace ol::loader
