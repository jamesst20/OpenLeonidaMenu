#include "ol_loader/system_memory.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>

#include <sys/sysctl.h>

namespace ol::loader {

std::vector<Mapping> mappingsOf(pid_t id) {
    constexpr int kind = 32; /* KERN_PROC_VMMAP */
    constexpr size_t smallest = 136;
    int query[] = {CTL_KERN, KERN_PROC, kind, id};
    size_t size = 0;
    if (sysctl(query, std::size(query), nullptr, &size, nullptr, 0) != 0 || size == 0) {
        return {};
    }
    std::vector<uint8_t> records(size + (size / 4) + 0x2000);
    size = records.size();
    if (sysctl(query, std::size(query), records.data(), &size, nullptr, 0) != 0) {
        return {};
    }
    std::vector<Mapping> mappings;
    for (size_t at = 0; at + smallest <= size;) {
        int32_t length = 0;
        Mapping mapping = {};
        std::memcpy(&length, &records[at], sizeof length);
        std::memcpy(&mapping.start, &records[at + 8], sizeof mapping.start);
        std::memcpy(&mapping.end, &records[at + 16], sizeof mapping.end);
        std::memcpy(&mapping.protection, &records[at + 56], sizeof mapping.protection);
        if (length < static_cast<int32_t>(smallest)) {
            break;
        }
        mappings.push_back(mapping);
        at += static_cast<size_t>(length);
    }
    return mappings;
}

bool isOwnEntry(pid_t id, uint64_t start, uint64_t size, int32_t protection) {
    return std::ranges::any_of(mappingsOf(id), [&](const Mapping &mapping) {
        return mapping.start == start && mapping.end == start + size && mapping.protection == protection;
    });
}

} // namespace ol::loader
