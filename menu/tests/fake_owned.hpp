#pragma once

#include "game.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <vector>

/* The list of the vehicles that Jason and Lucia own. The game has more in it than what matters here. */
class FakeOwned {
  public:
    static void use() {
        list_.count = 0;
        count_ = 0;
        std::memset(places_, 0, sizeof places_);
        list_.stride = sizeof vehicles_[0];
        std::memset(vehicles_, 0, sizeof vehicles_);
        ol::test::put(menu::addresses::ownedVehicles, &pointer_);
    }

    static void add(uint32_t id, uint32_t user, uint32_t garage, uint32_t nameKey) {
        places_[count_] = inUse_;
        uint8_t *const definition = definitions_[count_];
        uint8_t *const vehicle = vehicles_[count_++];
        list_.count++;
        std::memcpy(definition + 0x8, &nameKey, sizeof nameKey);
        std::memcpy(vehicle + 0x38, &definition, sizeof definition);
        std::memcpy(vehicle + 0x58, &user, sizeof user);
        std::memcpy(vehicle + 0x5c, &id, sizeof id);
        std::memcpy(vehicle + 0x70, &garage, sizeof garage);
    }

    /* The others stay where they are, and what was in its place too. */
    static void remove(uint32_t id) {
        for (uint32_t i = 0; i < count_; i++) {
            if (std::memcmp(vehicles_[i] + 0x5c, &id, sizeof id) == 0) {
                places_[i] = 0;
                list_.count--;
            }
        }
    }

    static void setStride(uint32_t stride) { list_.stride = stride; }

    /* The bytes of the first ones. */
    static std::vector<uint8_t> bytes(size_t count) {
        const uint8_t *const first = vehicles_[0];
        return {first, first + (count * sizeof vehicles_[0])};
    }

  private:
    static constexpr uint32_t most_ = 48;

    struct Header {
        const void *vehicles;
        uint32_t stride;
        uint32_t room;
        uint32_t count;
        uint32_t unknown[3];
        const void *places;
    };

    alignas(8) static inline uint8_t vehicles_[most_][0x88];
    static constexpr uint32_t inUse_ = 0x5ffff;
    static inline uint32_t places_[most_];
    alignas(8) static inline uint8_t definitions_[most_][0x10];
    static inline Header list_ = {
        .vehicles = vehicles_, .stride = 0x88, .room = most_, .count = 0, .unknown = {}, .places = places_};
    static inline const void *pointer_ = &list_;
    static inline uint32_t count_; /* of the places that were ever in use */
};
