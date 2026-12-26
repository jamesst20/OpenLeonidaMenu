#pragma once
#include "core/texture_abi.hpp"

#include "ol/native.hpp"

#include <set>
#include <vector>

/* Stand-ins for the natives and functions that the core itself uses. */

namespace ol::fake {

void reset();

/* One call of a native. */
struct Call {
    std::vector<NativeSlot> args;
    bool hadEmptyResult; /* as the game expects */
};

inline constexpr Handle player = {.lo = 0x1234, .hi = 0x5678};
inline constexpr Vec3 playerPosition = {1.5F, -2.25F, 30.0F};

/* What the game keeps about the player: a person who looks to the north. The rest is zeros at first. */
inline constexpr size_t kindField = 0x30;
inline constexpr size_t presenceField = 0x34;
inline constexpr size_t forwardField = 0x50;
extern uint8_t playerObject[0x200];

/* Of the player, or 0. */
uintptr_t entityObject(const Handle *entity);

extern std::vector<Call> playerHandleCalls;
void playerHandle(NativeContext *context);
void entityPosition(NativeContext *context);

/* The game's textures. A test sets which ones are loaded. */
extern std::set<uint64_t> loadedTextures;
extern int32_t textureRequests;
extern int32_t textureReleases;

int32_t requestTexture(const detail::TextureRequest *request);
void releaseTexture(int32_t request);
void textureLoaded(NativeContext *context);

extern std::vector<Call> drawTextureCalls;
void drawTexture(NativeContext *context);

/* What scripts drew in one frame. */
struct DrawList {
    static constexpr uint32_t capacity = 400;

    uint64_t drawings[capacity][10]; /* the first number is the texture */
    uint32_t count;
    uint32_t reserved;
};

/* The game keeps those of two frames. */
extern DrawList drawLists[2];

/* The one of the current frame. */
DrawList &drawList();

} // namespace ol::fake
