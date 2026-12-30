#include "bodyguard/follow_order.hpp"

#include "common/entity_data.hpp"

using namespace ol;

namespace {

/* The kind of what a vehicle does now, or 0. */
uint32_t taskOf(const Vehicle &vehicle) {
    constexpr uintptr_t list = 0x78;
    constexpr uintptr_t current = 0x10; /* which one of the list, or -1 */
    constexpr uintptr_t first = 0x20;
    constexpr uintptr_t kind = 0xd0;
    constexpr uint32_t mostTasks = 8;
    constexpr uint32_t kindBits = 0x7ff;
    const uintptr_t data = dataOf(vehicle, menu::addresses::vehicleTasks);
    const uintptr_t tasks = data ? memory::readPointer(data + list) : 0;
    const uint32_t place = tasks ? memory::read<uint32_t>(tasks + current) : mostTasks;
    const uintptr_t task = place < mostTasks ? memory::readPointer(tasks + first + (place * sizeof(uintptr_t))) : 0;
    return task ? memory::read<uint32_t>(task + kind) & kindBits : 0;
}

} // namespace

namespace followOrder {

void give(const Person &driver, const Vehicle &own, const Vehicle &ahead, int32_t metres) {
    constexpr float speed = 40.0F;
    constexpr int32_t style = 0x10003c; /* goes around others, and does not wait at lights */
    menu::natives::pedDriverSkill.call(driver, 1.0F);
    menu::natives::pedFollowVehicle.call(driver, own, ahead, speed, style, metres, 0);
}

bool isObeyed(const Person &driver, const Vehicle &own) {
    constexpr int32_t number = 0xd3;
    constexpr int32_t isOver = 7;
    constexpr uint32_t follows = 0x1d6;
    return menu::natives::pedOrderState.call<int32_t>(driver, number, 0) != isOver && taskOf(own) == follows;
}

} // namespace followOrder
