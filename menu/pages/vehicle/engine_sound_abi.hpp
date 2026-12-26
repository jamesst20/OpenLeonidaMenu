#pragma once

#include "ol/types.hpp"

namespace menu::abi {

enum class DataKind : uint32_t {
    Vehicle = 9,
    EngineSound = 139,
    SoundList = 168,
};

enum class SoundSlot : uint32_t {
    Engine = 0x1324c9da,
};

/* A sound and where it comes from, the way the game wants it. */
struct SoundSource {
    uintptr_t sound = 0;
    uintptr_t store = 0;
};

static_assert(sizeof(SoundSource) == 16);

} // namespace menu::abi
