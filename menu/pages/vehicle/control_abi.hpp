#pragma once

#include <stdint.h>

namespace menu::abi {

enum class Stopped : uint32_t {
    BrokenEngine = 2,
    UnderWater = 5,
};

enum class Who : int32_t { Script = 2 };

static_assert(sizeof(Stopped) == sizeof(uint32_t));
static_assert(sizeof(Who) == sizeof(int32_t));

} // namespace menu::abi
