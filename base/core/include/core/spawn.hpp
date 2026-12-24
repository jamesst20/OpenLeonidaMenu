#pragma once

/* The work behind requestPerson, requestProp, requestVehicle and changes of clothes, which takes some frames. */

namespace ol {

class Entity;

/* Adds one to madeEntities(). When that is full, the oldest one is no longer in it. */
void rememberMade(const Entity &entity);
void forgetMade();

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
