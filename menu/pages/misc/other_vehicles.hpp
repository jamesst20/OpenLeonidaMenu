#pragma once

#include "common/vehicle_swap.hpp"
#include "misc/nearby_pick.hpp"

/* Another vehicle for the people who drive around the player, while they drive on. */
namespace traffic {

inline constexpr float driveSpeed = 20.0F; /* metres per second */
inline constexpr int32_t driveStyle = 0x104083;

/* For the ones that the page is about, one after the other. */
void changeVehicles(NearbyPick &pick);

/* Which one they get */
extern ol::Page newVehiclePage;
void writeNewVehicle(ol::TextWriter &out);

void update(); /* every frame */
void forget();
bool stop(); /* see Feature::stop */

inline constexpr auto changeNeeds = ol::listOf<nearbyPick::needed, vehicleSwapNeeds, menu::natives::pedDriveAround>;

} // namespace traffic
