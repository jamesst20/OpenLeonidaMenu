#include "ol/ray.hpp"

#include "ol/camera.hpp"
#include "ol/player.hpp"

namespace ol {

namespace {

constexpr int32_t done = 2;
constexpr float cameraStart = 0.5F; /* metres in front of it */

} // namespace

bool castRay(const Vec3 &from, const Vec3 &to, RayKind kind, const Entity &ignored, RayEnd &out) {
    /* The game writes these, and expects them to stay in place. */
    static struct {
        int32_t hit = 0;
        Vec3 end;
        Vec3 normal;
        alignas(16) Handle entity;
    } found;
    if (!natives::rayStart.isKnown()) {
        return false;
    }
    const auto ray = natives::rayStart.call<int64_t>(from, to, kind, ignored, 0);
    found = {};
    if (natives::rayResult.call<int32_t>(ray, &found.hit, &found.end, &found.normal, &found.entity, 0) != done) {
        return false;
    }
    out = {.hit = found.hit != 0, .position = found.hit != 0 ? found.end : to, .entity = Entity(found.entity)};
    return true;
}

bool cameraRay(float reach, RayEnd &out) {
    const Vec3 camera = cameraPosition();
    const Vec3 forward = cameraForward();
    return castRay(camera + (forward * cameraStart), camera + (forward * reach), RayKind::Everything, Player::current(),
                   out);
}

} // namespace ol
