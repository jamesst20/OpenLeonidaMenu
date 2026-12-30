#pragma once

#include "ol/ol.hpp"

/* What the card beside the menu shows about the vehicle that a row stands for: its picture, how well it drives, and
 * what kind it is. */
struct VehicleCard {
    ol::VehicleModel model = ol::VehicleModel::None;
    ol::Vehicle vehicle; /* the one in the world, if there is one: it may have better parts */

    static VehicleCard of(const ol::Vehicle &vehicle);

    /* The one that the player is in or used last. */
    static VehicleCard ofLast();

    [[nodiscard]] ol::Texture picture() const;
    void write(ol::PictureFacts &out) const;
};

/* For the context of a row that always stands for the same vehicle, such as the last one. */
struct VehicleCardSource {
    VehicleCard (*card)();

    /* None for a row without a context. */
    static VehicleCard cardOf(const ol::Item &row) {
        return row.hasContext() ? row.context<VehicleCardSource>().card() : VehicleCard{};
    }
};

inline constexpr VehicleCardSource lastVehicleCard = {VehicleCard::ofLast};
