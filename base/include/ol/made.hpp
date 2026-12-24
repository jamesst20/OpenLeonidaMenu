#pragma once

#include "ol/entity.hpp"

namespace ol {

/* Everything that requestPerson, requestVehicle and requestProp have made and that is still in the world, the oldest
 * first. The list is worked out anew by each call. */
List<const Entity> madeEntities();

} // namespace ol
