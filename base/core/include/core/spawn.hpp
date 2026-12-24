#pragma once

/* The work behind requestPerson, requestProp, requestVehicle and changes of clothes, which takes some frames. */

namespace ol {

void resetPersonSpawning();
void resetPropSpawning();
void resetVehicleSpawning();
void resetClothes();

/* Call once per game frame while the player can play. */
void updatePersonSpawning();
void updatePropSpawning();
void updateVehicleSpawning();
void updateClothes();

} // namespace ol
