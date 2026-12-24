#include "ol/camera.hpp"

#include "ol/memory.hpp"
#include "ol/native.hpp"

namespace ol {

Vec3 cameraPosition() {
    return natives::cameraPosition.call<Vec3>();
}

Vec3 cameraForward() {
    Vec3 forward = memory::read<Vec3>(addresses::cameraForward.get());
    forward.w = 0.0F;
    return forward;
}

} // namespace ol
