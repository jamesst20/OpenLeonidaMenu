#pragma once

#include "vehicle/plate.hpp"

#include "ol/ol.hpp"

/* A vehicle and all that it wears, as numbers for the settings: the two halves of its model, then the parts. The text
 * on its plate is a setting of its own. */
class SavedCar {
  public:
    static constexpr int32_t partsStart = 2;

    constexpr ol::List<uint32_t> numbers() { return numbers_; }
    constexpr plate::Text &plateText() { return plateText_; }
    [[nodiscard]] constexpr const plate::Text &plateText() const { return plateText_; }

    [[nodiscard]] bool isEmpty() const { return model() == ol::VehicleModel::None; }

    [[nodiscard]] ol::VehicleModel model() const {
        return static_cast<ol::VehicleModel>((uint64_t{numbers_[1]} << 32U) | numbers_[0]);
    }

    void clear() {
        for (uint32_t &number : numbers_) {
            number = 0;
        }
        plateText_ = {};
    }

    void save(const ol::Vehicle &vehicle) {
        ol::VehiclePart room[ol::mostWornParts];
        clear();
        numbers_[0] = static_cast<uint32_t>(vehicle.model());
        numbers_[1] = static_cast<uint32_t>(vehicle.model() >> 32U);
        int32_t used = partsStart;
        for (const ol::VehiclePart &part : vehicle.parts(room)) {
            numbers_[used++] = part.id;
        }
        plateText_ = plate::textOf(vehicle);
    }

    [[nodiscard]] ol::List<ol::VehiclePart> parts(ol::List<ol::VehiclePart> room) const {
        int32_t used = 0;
        for (int32_t i = partsStart; i < ol::count(numbers_); i++) {
            if (const ol::VehiclePart part = ol::partOf(numbers_[i])) {
                room[used++] = part;
            }
        }
        return {room.begin(), used};
    }

  private:
    uint32_t numbers_[partsStart + ol::mostWornParts] = {};
    plate::Text plateText_;
};
