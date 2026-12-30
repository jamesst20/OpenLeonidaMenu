#pragma once

#include "ol/ol.hpp"

/* Where a vehicle fits, from the size of its model. */

/* How a vehicle stands in the world. */
struct VehiclePose {
    ol::Vec3 ground; /* below its middle, where the wheels stand */
    ol::Vec3 forward;
    ol::Vec3 right;

    [[nodiscard]] ol::Vec3 up() const;

    /* The same one somewhere else. */
    [[nodiscard]] VehiclePose movedBy(const ol::Vec3 &way) const;
};

/* In metres. */
class VehicleSize {
  public:
    VehicleSize() = default;
    explicit VehicleSize(const ol::Vehicle &vehicle);

    /* False for a model without a size. */
    explicit operator bool() const { return height_ > 0.0F; }

    [[nodiscard]] float halfLength() const { return halfLength_; }
    [[nodiscard]] float halfWidth() const { return halfWidth_; }
    [[nodiscard]] float height() const { return height_; }

    [[nodiscard]] VehiclePose poseOf(const ol::Vehicle &vehicle) const;

    /* Where the game wants such a vehicle for it to stand like that. */
    [[nodiscard]] ol::Vec3 positionIn(const VehiclePose &pose) const;

  private:
    [[nodiscard]] ol::Vec3 toBottom(const VehiclePose &pose) const;

    float halfLength_ = 0.0F;
    float halfWidth_ = 0.0F;
    float height_ = 0.0F;
    ol::Vec3 bottom_; /* the middle of its lower side, along its own axes */
};

/* The ground close to a place, also when that is a bit below it. Returns false when there is none. */
bool findGround(const ol::Vec3 &place, const ol::Entity &ignored, ol::Vec3 &ground);

/* Whether nothing is in the way of a vehicle that stands like that. People do not count. */
bool hasRoom(const VehiclePose &pose, const VehicleSize &size, const ol::Entity &ignored);

/* Room for a vehicle in place of another one, which is ignored: right there, or else a bit beside, before or behind it.
 * On the ground it is somewhere with ground below all of it. Changes the pose of the old one to that of the new one. */
bool findRoomInPlaceOf(const ol::Vehicle &old, const VehicleSize &oldSize, const VehicleSize &size, bool onGround,
                       VehiclePose &pose);

/* Room to leave a vehicle behind where another one will be, rather at the side of the road. Without
 * any the pose is the one straight behind, and this returns false. */
bool findRoomBehind(const ol::Vehicle &vehicle, const VehiclePose &ahead, const VehicleSize &aheadSize,
                    const VehicleSize &size, bool onGround, VehiclePose &pose);

/* Whether there is at most that much between the boxes around two vehicles, in metres. */
bool areWithin(float gap, const ol::Vehicle &one, const ol::Vehicle &other);
