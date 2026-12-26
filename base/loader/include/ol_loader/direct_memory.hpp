#pragma once

#include <cstdint>
#include <span>

#include "ol_loader/process.hpp"

/* Writes to the memory of a running process without attaching to it: looks up in its page tables where a page is, and
 * writes there. The process does not notice, and it does not matter whether it may write to the page itself. */

namespace ol::loader {

/* Whether a whole page looks the same through its place in the page tables and through the system. False unless the page
 * holds something, as zeros would prove nothing. To be asked before anything is written. */
bool isPlaceRight(const Process &process, uint64_t address);

/* Writes only to pages that are there. Each part must hold what the system shows at that address just before it is
 * written, and is read back through the system afterwards. */
bool writeDirectly(const Process &process, uint64_t address, std::span<const uint8_t> bytes);

/* Changes an aligned word if it holds `before`. */
bool replaceDirectly(const Process &process, uint64_t address, uint64_t before, uint64_t after);

} // namespace ol::loader
