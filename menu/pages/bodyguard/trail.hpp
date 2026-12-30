#pragma once

#include "common/fixed_list.hpp"

/* Where the player drove, so that a vehicle can be put behind them on the same road. */
class Trail {
  public:
    struct Point {
        ol::Vec3 position;
        ol::Vec3 forward;
    };

    /* Call it often while the player drives. */
    void follow(const Point &player) {
        constexpr float pointDistance = 10.0F; /* metres */
        constexpr float jump = 60.0F;
        const float driven = points_.isEmpty() ? 0.0F : last().position.distance(player.position);
        if (driven > jump) {
            points_.clear(); /* a teleport */
        }
        if (!points_.isEmpty() && driven < pointDistance) {
            return;
        }
        if (points_.isFull()) {
            points_.remove(0);
        }
        points_.add(player);
    }

    /* The last place at least that many metres away for which `isFree` returns true, or nullptr when the trail is too
     * short. */
    template <typename Check>
    [[nodiscard]] const Point *behind(const ol::Vec3 &player, float distance, Check isFree) const {
        for (int32_t i = points_.size() - 1; i >= 0; i--) {
            if (points_[i].position.distance(player) >= distance && isFree(points_[i].position)) {
                return &points_[i];
            }
        }
        return nullptr;
    }

    void forget() { points_.clear(); }

  private:
    [[nodiscard]] const Point &last() const { return points_[points_.size() - 1]; }

    FixedList<Point, 32> points_;
};
