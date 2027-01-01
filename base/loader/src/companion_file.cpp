#include "ol_loader/companion.hpp"

/* The build names the packed program in OL_COMPANION. */

#ifdef OL_COMPANION
__asm__(".section .rodata.companion, \"a\", @progbits\n"
        ".balign 16\n"
        ".globl ol_companion_start, ol_companion_end\n"
        "ol_companion_start:\n"
        ".incbin \"" OL_COMPANION "\"\n"
        "ol_companion_end:\n"
        ".previous\n");

extern "C" const uint8_t ol_companion_start[];
extern "C" const uint8_t ol_companion_end[];
#endif

namespace ol::loader {

std::span<const uint8_t> packedCompanion() {
#ifdef OL_COMPANION
    return {ol_companion_start, ol_companion_end};
#else
    return {};
#endif
}

} // namespace ol::loader
