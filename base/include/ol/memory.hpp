#pragma once

#include "ol/types.hpp"

/*
 * Reading and writing the game's memory:
 *
 *     const auto health = memory::read<float>(person + 0x280);
 *     memory::write<float>(person + 0x280, 200.0F);
 *
 * Null, wild and code addresses are refused: reads give 0 and writes return false. An address that
 * looks right but is no longer mapped still crashes the game, so read pointers fresh each time
 * instead of keeping them.
 */

namespace ol::memory {

/* Whether `size` bytes at this address may be game data. */
bool isReadable(uintptr_t address, size_t size);

/* Fills `out` with zeros when it may not be read. */
bool readBytes(uintptr_t address, void *out, size_t size);
bool writeBytes(uintptr_t address, const void *data, size_t size);

/* Keeps the compiler from guessing T. */
template <typename T> struct Same {
    using Type = T;
};

template <typename T> [[nodiscard]] T read(uintptr_t address) {
    T value; // NOLINT(cppcoreguidelines-pro-type-member-init): readBytes always fills it
    readBytes(address, &value, sizeof value);
    return value;
}

/* Name the type, so that it does not depend on how the value is written: write<uint8_t>(address, 1). */
template <typename T> bool write(uintptr_t address, const typename Same<T>::Type &value) {
    return writeBytes(address, &value, sizeof value);
}

/* Reads a pointer, or 0 when it does not point at readable memory. */
[[nodiscard]] uintptr_t readPointer(uintptr_t address);

/*
 * Follows a chain of pointers: reads the pointer at `address` and adds the first offset, reads the
 * pointer there and adds the second, and so on. Returns the last address without reading it, or 0
 * when a pointer on the way is bad.
 *
 *     const uintptr_t health = memory::follow(addresses::playerPed.get(), 0x280);
 */
template <typename... Offsets> [[nodiscard]] uintptr_t follow(uintptr_t address, Offsets... offsets) {
    const auto step = [&address](uint64_t offset) {
        const uintptr_t next = readPointer(address);
        address = next != 0 ? next + offset : 0;
        return address != 0;
    };
    (step(offsets) && ...);
    return address;
}

} // namespace ol::memory
