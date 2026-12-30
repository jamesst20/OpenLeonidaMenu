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
        list_.stride = sizeof vehicles_[0];
        std::memset(vehicles_, 0, sizeof vehicles_);
        ol::test::put(menu::addresses::ownedVehicles, &pointer_);
    }

    static void add(uint32_t id, uint32_t user, uint32_t garage, uint32_t nameKey) {
        uint8_t *const definition = definitions_[list_.count];
        uint8_t *const vehicle = vehicles_[list_.count++];
        std::memcpy(definition + 0x8, &nameKey, sizeof nameKey);
        std::memcpy(vehicle + 0x38, &definition, sizeof definition);
        std::memcpy(vehicle + 0x58, &user, sizeof user);
        std::memcpy(vehicle + 0x5c, &id, sizeof id);
        std::memcpy(vehicle + 0x70, &garage, sizeof garage);
    }

    static void remove(uint32_t id) {
        for (uint32_t i = 0; i < list_.count; i++) {
            if (std::memcmp(vehicles_[i] + 0x5c, &id, sizeof id) == 0) {
                std::memcpy(vehicles_[i], vehicles_[--list_.count], sizeof vehicles_[i]);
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
    };

    alignas(8) static inline uint8_t vehicles_[most_][0x88];
    alignas(8) static inline uint8_t definitions_[most_][0x10];
    static inline Header list_ = {.vehicles = vehicles_, .stride = 0x88, .room = most_, .count = 0};
    static inline const void *pointer_ = &list_;
};
