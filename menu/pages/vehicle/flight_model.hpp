#pragma once

#include "ol/types.hpp"

/* How a vehicle with wheels flies like a plane. This is only the calculation: plane_flight.hpp has the vehicle. */
namespace flight {

/* Where the nose and the right wing would point, one metre long. */
struct Attitude {
    ol::Vec3 forward = {.y = 1.0F};
    ol::Vec3 right = {.x = 1.0F};

    [[nodiscard]] constexpr ol::Vec3 up() const {
        return {
            .x = (right.y * forward.z) - (right.z * forward.y),
            .y = (right.z * forward.x) - (right.x * forward.z),
            .z = (right.x * forward.y) - (right.y * forward.x),
        };
    }
};

/* From -1 to 1. */
struct Controls {
    float pitch = 0.0F; /* nose up */
    float roll = 0.0F;  /* to the right */
    float yaw = 0.0F;   /* to the left */
    bool throttle = false;
    bool brake = false;
};

/* Metres per second. */
struct Speeds {
    float takeOff = 0.0F; /* below it, the wings carry only a part of the weight */
    float top = 0.0F;     /* in level flight */
};

/* Take-off comes sooner for a low top speed. */
Speeds speedsFor(float top);

/* Radians per second, as Entity::setSpin wants them. */
struct Spin {
    float pitch = 0.0F;
    float roll = 0.0F;
    float yaw = 0.0F;
};

/* The velocity after some time in the air. */
ol::Vec3 nextVelocity(const ol::Vec3 &velocity, const Attitude &attitude, const Controls &controls,
                      const Speeds &speeds, float seconds);

/* How fast it should turn. */
Spin spinFor(const ol::Vec3 &velocity, const Attitude &attitude, const Controls &controls, const Speeds &speeds);

/* What the game says about the vehicle in this frame. */
struct Body {
    ol::Vec3 velocity;
    Attitude attitude;
    float height = 0.0F; /* of its middle above the ground or water */
};

struct Motion {
    ol::Vec3 velocity;
    Spin spin;
};

/* Decides when it flies and when it is an ordinary vehicle. */
class Flight {
  public:
    /* Call every frame. Returns false for an ordinary vehicle, which `motion` is not for. */
    bool update(const Body &body, const Controls &controls, const Speeds &speeds, float seconds, Motion &motion);

    /* The vehicle is on its own again. */
    void end();

    [[nodiscard]] bool isFlying() const { return isFlying_; }

  private:
    [[nodiscard]] bool canStart(const Body &body, const Controls &controls, const Speeds &speeds) const;
    [[nodiscard]] bool hasEnded(const Body &body, const Controls &controls, const Speeds &speeds) const;

    bool isFlying_ = false;
    bool hasLeftGround_ = false;
    bool mustLetGo_ = false; /* of the stick, after a landing, before it takes off again */
    float restSeconds_ = 0.0F;
    ol::Vec3 given_; /* the last velocity it got */
    Spin spin_;
};

} // namespace flight
