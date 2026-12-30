#pragma once

#include "common/fixed_list.hpp"

/* How many of those who are near. */
enum class HowMany : int32_t { Nearest, Three, Five, All, Picked };

/*
 * People or vehicles that were chosen once and stay chosen, whoever comes nearer later. It knows nothing of the game:
 * who is there comes from outside, the nearest first.
 */
class LockedChoice {
  public:
    static constexpr int32_t most = 50;
    using Entities = FixedList<ol::Entity, most>;

    enum class Change : uint8_t {
        None,
        Replaced, /* somebody is gone, and somebody else came in their place */
        Fewer,
        Nobody, /* the last one is gone */
    };

    [[nodiscard]] const Entities &entities() const { return chosen_; }
    [[nodiscard]] bool isEmpty() const { return chosen_.isEmpty(); }
    [[nodiscard]] bool has(const ol::Entity &entity) const { return chosen_.has(entity); }

    void clear() { chosen_.clear(); }

    /* Starts over. For Picked that is with nobody. */
    void choose(HowMany howMany, const Entities &nearestFirst) {
        howMany_ = howMany;
        clear();
        fillUp(nearestFirst);
    }

    /* Adds somebody, or takes them out again. Returns whether they are chosen now. */
    bool toggle(const ol::Entity &entity) {
        for (int32_t i = 0; i < chosen_.size(); i++) {
            if (chosen_[i] == entity) {
                chosen_.remove(i);
                return false;
            }
        }
        return chosen_.add(entity);
    }

    /* Forgets who is gone. The others stay, and `findNearest` is only asked when somebody new is needed. */
    template <typename IsThere, typename FindNearest> Change update(IsThere isThere, FindNearest findNearest) {
        const int32_t before = chosen_.size();
        for (int32_t i = before - 1; i >= 0; i--) {
            if (!isThere(chosen_[i])) {
                chosen_.remove(i);
            }
        }
        const int32_t left = chosen_.size();
        if (left == before) {
            return Change::None;
        }
        if (howMany_ != HowMany::Picked && (howMany_ != HowMany::All || left == 0)) {
            fillUp(findNearest());
        }
        if (chosen_.size() > left) {
            return Change::Replaced;
        }
        return left == 0 ? Change::Nobody : Change::Fewer;
    }

  private:
    [[nodiscard]] int32_t wanted() const {
        switch (howMany_) {
        case HowMany::Nearest:
            return 1;
        case HowMany::Three:
            return 3;
        case HowMany::Five:
            return 5;
        case HowMany::All:
            return most;
        case HowMany::Picked:
            break;
        }
        return 0;
    }

    void fillUp(const Entities &nearestFirst) {
        for (const ol::Entity &entity : nearestFirst) {
            if (chosen_.size() < wanted() && !chosen_.has(entity)) {
                chosen_.add(entity);
            }
        }
    }

    HowMany howMany_ = HowMany::Nearest;
    Entities chosen_;
};
