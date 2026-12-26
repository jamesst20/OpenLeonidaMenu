#pragma once

#include <cstdint>
#include <span>

namespace ol::loader {

/* Adds `distance` to every address in an image that was linked at 0.
 *
 * `places` says where those are, in the packed form of ELF files (RELR): an even number is the place of one address. An
 * odd number is about the 63 places that follow, with a bit for each one that has an address. */
void moveAddresses(std::span<uint8_t> image, std::span<const uint64_t> places, uint64_t distance);

} // namespace ol::loader
