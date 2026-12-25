#pragma once

#include "common/fixed_list.hpp"

#include "ol/ol.hpp"

/* Knocks people off their feet, even those who only stumble from a single blow. */
class Topple {
  public:
    static constexpr auto needs = ol::listOf<ol::natives::explosion, menu::natives::pedIsDown>;

    /* They fall away from the player. */
    void start(const ol::Entity &person) { add(person, false); }

    /* They fall towards the player, who feels nothing of the push. */
    void pullDown(const ol::Entity &person) { add(person, true); }

    /* Every frame. */
    void update() {
        for (int32_t i = falling_.size() - 1; i >= 0; i--) {
            if (!falling_[i].update()) {
                falling_.remove(i);
            }
        }
    }

    void forget() { falling_.clear(); }

  private:
    struct Fall {
        ol::Entity person;
        bool isPulled = false;
        uint32_t since = 0;

        /* Returns false once they lie down, or when nothing helps. */
        [[nodiscard]] bool update() const {
            constexpr uint32_t jets = 4;
            constexpr uint32_t framesBetween = 10;
            const uint32_t age = ol::frameNumber() - since;
            if (!person || age >= jets * framesBetween || (menu::natives::pedIsDown.call<uint32_t>(person) & 1U) != 0) {
                return false;
            }
            if (age % framesBetween == 0) {
                spray();
            }
            return true;
        }

        /* A jet of water that nobody sees or hears, at their feet. */
        void spray() const {
            constexpr int32_t waterJet = 10;
            constexpr float strength = 2.0F; /* with less, some only trip */
            constexpr float beside = 0.8F;   /* metres */
            constexpr ol::Vec3 toTheFeet = {.z = 1.0F};
            constexpr bool invisible = true;
            const ol::Vec3 position = person.position();
            const ol::Vec3 away = (position - ol::Player::current().position()).horizontal().normalized();
            ol::natives::explosion.call(position + (away * (isPulled ? beside : -beside)) - toTheFeet, waterJet, 0,
                                        strength, false, invisible, 0.0F);
        }
    };

    void add(const ol::Entity &person, bool isPulled) {
        falling_.add({.person = person, .isPulled = isPulled, .since = ol::frameNumber()});
    }

    FixedList<Fall, 32> falling_;
};
