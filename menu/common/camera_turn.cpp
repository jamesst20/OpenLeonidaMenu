#include "common/camera_turn.hpp"

using namespace ol;

float pitchOf(const Vec3 &direction) {
    return headingOf(-direction.z, direction.horizontalLength());
}

float withinHalfTurn(float angle) {
    const float turned = withinTurn(angle);
    return turned > pi ? turned - fullTurn : turned;
}

void turnCameraTo(float heading, float pitch) {
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    const Vec3 body = vehicle ? vehicle.forward() : player.forward();
    menu::natives::cameraAim.call(withinHalfTurn(heading - headingOf(body.x, body.y)), pitch - pitchOf(body));
}
