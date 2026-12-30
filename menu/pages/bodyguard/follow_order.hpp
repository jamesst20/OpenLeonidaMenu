#pragma once

#include "ol/ol.hpp"

/* The order to drive after somebody. The game gives it up without a word, for example when the driver still closes the
 * door or does something else in between. */
namespace followOrder {

void give(const ol::Person &driver, const ol::Vehicle &own, const ol::Vehicle &ahead, int32_t metres);

/* Whether the driver still has it, and the vehicle is driven that way. */
bool isObeyed(const ol::Person &driver, const ol::Vehicle &own);

inline constexpr auto needs = ol::listOf<menu::natives::pedFollowVehicle, menu::natives::pedDriverSkill,
                                         menu::natives::pedOrderState, menu::addresses::vehicleTasks>;

} // namespace followOrder
