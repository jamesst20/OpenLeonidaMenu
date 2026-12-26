#include "common/bullet.hpp"

using namespace ol;

void fireBullet(const Vec3 &from, const Vec3 &to, Weapon weapon, int32_t damage) {
    constexpr float ownSpeed = -1.0F; /* the weapon's */
    menu::natives::bullet.call(from, to, damage, true, weapon, Player::current(), true, ownSpeed, true);
}
