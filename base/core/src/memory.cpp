#include "ol/memory.hpp"

#include "core/host.hpp"
#include "ol/trace.hpp"

namespace ol::memory {

namespace {

constexpr uintptr_t lowest = 0x10000;
#ifdef __aarch64__
constexpr uintptr_t highest = 0x1000000000000; /* only for the tests, on an ARM computer */
#else
constexpr uintptr_t highest = 0x800000000000;
#endif

/* The game's code can be run but not read, so touching it crashes. */
bool overlapsCode(uintptr_t address, size_t size) {
    return address < addresses::codeEnd.get() && address + size > host()->imageBase;
}

} // namespace

bool isReadable(uintptr_t address, size_t size) {
    return address >= lowest && address < highest && size <= highest - address && !overlapsCode(address, size);
}

bool readBytes(uintptr_t address, void *out, size_t size) {
    if (!isReadable(address, size)) {
        __builtin_memset(out, 0, size);
        return false;
    }
    __builtin_memcpy(out, reinterpret_cast<const void *>(address), size);
    return true;
}

bool writeBytes(uintptr_t address, const void *data, size_t size) {
    const bool isAllowed = isReadable(address, size);
    if (trace::level >= 1) {
        trace::write(address, data, size, !isAllowed, __builtin_return_address(0));
    }
    if (!isAllowed) {
        return false;
    }
    __builtin_memcpy(reinterpret_cast<void *>(address), data, size);
    return true;
}

uintptr_t readPointer(uintptr_t address) {
    const auto value = read<uintptr_t>(address);
    return isReadable(value, 1) ? value : 0;
}

} // namespace ol::memory
