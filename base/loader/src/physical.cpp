#include "ol_loader/physical.hpp"

#include <algorithm>
#include <array>

#include <ps5/kernel.h>

#include "ol_loader/log.hpp"
#include "ol_loader/page_tables.hpp"

extern "C" const unsigned long KERNEL_ADDRESS_DMAP_BASE;

namespace ol::loader {

namespace {

class ConsoleMemory : public KernelMemory {
  public:
    bool read(uint64_t address, std::span<uint8_t> out) override {
        return kernel_copyout(static_cast<intptr_t>(address), out.data(), out.size()) == 0;
    }

    bool write(uint64_t address, std::span<const uint8_t> bytes) override {
        return kernel_copyin(bytes.data(), static_cast<intptr_t>(address), bytes.size()) == 0;
    }

    template <typename T> bool readValue(uint64_t address, T &value) {
        return read(address, {reinterpret_cast<uint8_t *>(&value), sizeof value});
    }
} memory;

/* The physical address of a process's first page table. */
std::optional<uint64_t> tableOf(pid_t id) {
    constexpr uint64_t rootPlace = 0x20; /* in the pmap: the kernel's address of the table, then the physical one */
    const auto process = static_cast<uint64_t>(kernel_get_proc(id));
    uint64_t space = 0;
    std::array<uint64_t, 2> root = {};
    if (process == 0 || !memory.readValue(process + KERNEL_OFFSET_PROC_P_VMSPACE, space) || space == 0 ||
        !memory.readValue(space + KERNEL_OFFSET_VMSPACE_VM_PMAP + rootPlace, root) || root[1] == 0 ||
        root[0] - root[1] != KERNEL_ADDRESS_DMAP_BASE) {
        return std::nullopt;
    }
    return root[1];
}

/* That of the process that was written last is kept, as the loader only writes one. */
const AddressSpace *spaceOf(pid_t id) {
    static AddressSpace space;
    static pid_t owner = -1;
    if (owner == id) {
        return &space;
    }
    const std::optional<uint64_t> kernel = tableOf(0);
    const std::optional<uint64_t> process = tableOf(id);
    if (!kernel || !process) {
        log("write: the page tables of pid ", id, " were not found");
        return nullptr;
    }
    space = {.direct = KERNEL_ADDRESS_DMAP_BASE, .kernelTable = *kernel, .processTable = *process};
    owner = id;
    return &space;
}

/* The debugger can report success without reading, which two different fillings show. */
bool readCertain(const Process &process, uint64_t address, std::span<uint8_t> out) {
    static std::array<uint8_t, mostWritten> room;
    const std::span<uint8_t> again = std::span(room).first(out.size());
    std::ranges::fill(out, 0xcc);
    std::ranges::fill(again, 0x33);
    return process.readBytes(address, out) && process.readBytes(address, again) && std::ranges::equal(out, again);
}

} // namespace

bool writePhysical(const Process &process, uint64_t address, Bytes bytes) {
    static std::array<uint8_t, mostWritten> room;
    if (bytes.empty()) {
        return true;
    }
    const AddressSpace *const space = spaceOf(process.id());
    if (!space) {
        return false;
    }
    size_t done = 0;
    while (done < bytes.size()) {
        const uint64_t at = address + done;
        const size_t size = std::min(bytes.size() - done, mostWritten - static_cast<size_t>(at % mostWritten));
        const std::span<uint8_t> now = std::span(room).first(size);
        if (!readCertain(process, at, now)) {
            log("write: ", Hex{at}, " cannot be read");
            return false;
        }
        const WriteResult result = writeData(memory, *space, at, now, bytes.subspan(done, size));
        if (result != WriteResult::Done) {
            log("write: ", Hex{at}, ", ", size, " bytes: error ", static_cast<int32_t>(result));
            return false;
        }
        done += size;
    }
    return true;
}

} // namespace ol::loader
