#include "fake_natives.hpp"

#include "game.hpp"
#include "ol/entity.hpp"

#include <cstring>

namespace ol::fake {

alignas(16) uint8_t playerObject[0x200];
std::vector<Call> playerHandleCalls;
std::vector<Call> drawTextureCalls;
std::set<uint64_t> loadedTextures;
int32_t textureRequests;
int32_t textureReleases;
DrawList drawLists[2];

namespace {

Call record(const NativeContext &context) {
    return {
        .args = {context.args, context.args + context.argumentCount},
        .hadEmptyResult = context.result[0].u == 0 && context.result[1].u == 0,
    };
}

} // namespace

void reset() {
    constexpr auto person = EntityKind::Person;
    constexpr Vec3 north = {.y = 1.0F};
    playerHandleCalls.clear();
    drawTextureCalls.clear();
    loadedTextures.clear();
    textureRequests = 0;
    textureReleases = 0;
    std::memset(drawLists, 0, sizeof drawLists);
    std::memset(playerObject, 0, sizeof playerObject);
    std::memcpy(playerObject + kindField, &person, sizeof person);
    std::memcpy(playerObject + forwardField, &north, sizeof north);
}

uintptr_t entityObject(const Handle *entity) {
    return *entity == player ? reinterpret_cast<uintptr_t>(playerObject) : 0;
}

void playerHandle(NativeContext *context) {
    playerHandleCalls.push_back(record(*context));
    std::memcpy(context->result, &player, sizeof player);
}

void entityPosition(NativeContext *context) {
    if (std::memcmp(context->args, &player, sizeof player) == 0) {
        std::memcpy(context->result, &playerPosition, sizeof playerPosition);
    }
}

int32_t requestTexture(const detail::TextureRequest * /*request*/) {
    return textureRequests++;
}

void releaseTexture(int32_t /*request*/) {
    textureReleases++;
}

void textureLoaded(NativeContext *context) {
    context->result[0].u = loadedTextures.contains(context->args[0].u) ? 1 : 0;
}

void drawTexture(NativeContext *context) {
    drawTextureCalls.push_back(record(*context));
    DrawList &list = drawList();
    list.drawings[list.count++][0] = context->args[1].u;
}

DrawList &drawList() {
    return drawLists[test::game.frameIndex & 1];
}

} // namespace ol::fake
