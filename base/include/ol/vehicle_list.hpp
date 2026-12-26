#pragma once

#include "ol/menu.hpp"
#include "ol/vehicle_model.hpp"

/* What a menu shows about each vehicle. */

namespace ol {

enum class VehicleKind : uint8_t {
    Super,
    Sports,
    Muscle,
    Coupe,
    Sedan,
    Compact,
    Suv,
    Pickup,
    OffRoad,
    Van,
    Motorcycle,
    Bicycle,
    Truck,
    Service,
    Emergency,
    Military,
    Boat,
    Helicopter,
    Plane,
    Train,
    Trailer,
};

inline constexpr int32_t vehicleKinds = static_cast<int32_t>(VehicleKind::Trailer) + 1;

struct VehicleInfo {
    VehicleModel model = VehicleModel::None;
    const char *englishName = "";
    Texture picture;      /* some have none */
    uint32_t textKey = 0; /* of the name in the game, or 0 when it has none or gives several the same */
    VehicleKind kind = VehicleKind::Super;
};

/* Sorted by kind, then by name. */
List<const VehicleInfo> allVehicles();
List<const VehicleInfo> vehiclesOf(VehicleKind kind);

/* Or nullptr. */
const VehicleInfo *infoOf(VehicleModel model);

/* In the player's language when the game has it, or else in English. Do not keep it, like any gameText. */
const char *nameOf(const VehicleInfo &info);

/* A title for a group, such as "Sedans". */
const char *nameOf(VehicleKind kind);

} // namespace ol
