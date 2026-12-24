#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "core/host.hpp"

/* What is known about each supported version of the game, generated from the offsets files. */

namespace ol::loader {

enum class OffsetKind : uint8_t { None, Address, Native, Value };

struct OffsetEntry {
    const char *name = "";
    OffsetKind kind = OffsetKind::None;
    uint64_t uid = 0; /* of a native: a constant in its code that is the same in every version */
};

struct Build {
    const char *version;
    const char *const *titleIds; /* ends with nullptr */
    uint64_t imageBase;          /* addresses count from here */
    uint64_t value[offsetCount]; /* by OffsetId::index, unknownOffset when this version lacks it */

    [[nodiscard]] bool hasTitle(std::string_view title) const;

    /* An entry in a game that is mapped at `base`: a live address, a plain value, or unknownOffset. */
    [[nodiscard]] uint64_t entry(uint32_t index, uint64_t base) const;
};

extern const List<const OffsetEntry> offsetEntries; /* by OffsetId::index */
extern const List<const Build> builds;

/* The title ids of all builds together, ending with nullptr. */
extern const char *const titleIds[];

/* The build for a title and game version, or nullptr when it is not supported. */
const Build *findBuild(std::string_view title, std::string_view version);

/* The first "key": "value" of a JSON text, for the few strings the loader needs. */
std::optional<std::string> jsonString(std::string_view text, std::string_view key);

} // namespace ol::loader
