#include "ol/motion.hpp"

namespace ol {

// NOLINTNEXTLINE(misc-const-correctness): the native writes the height
bool surfaceBelow(const Vec3 &position, float &height) {
    return natives::surfaceHeight.call<bool>(position, 1, &height);
}

} // namespace ol
