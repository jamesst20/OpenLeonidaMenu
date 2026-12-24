#pragma once

#include "ol/model.hpp"
#include "ol/person.hpp"
#include "ol/vehicle_model.hpp"
#include "ol/vehicle_part.hpp"

/* Cars, boats, aircraft and trailers. */

namespace ol {

class Vehicle : public Entity {
  public:
    constexpr Vehicle() = default;
    explicit constexpr Vehicle(const Handle &handle) : Entity(handle) {}

    /* How many seats it has. A trailer has none. The last ones may be places outside where somebody can hold on, such
     * as the roof of a car. */
    [[nodiscard]] int32_t seatCount() const;
    /* Only the ones to sit on, which come first. */
    [[nodiscard]] int32_t insideSeatCount() const;
    [[nodiscard]] bool isSeatFree(int32_t seat) const;

    /* Like new, with the engine running. This ends setInvincible: the game does not repair what cannot break. */
    void repair() const;
    void repairEngine() const;

    void explode() const;

    /* Starts the engine and keeps it running without a driver, until letEngineStop(). */
    void startEngine() const;
    void letEngineStop() const;

    /* The tank or battery, from 0 to 1. */
    void setFuel(float amount) const;

    void wash() const;

    /* Sets it on its wheels, on the ground below it. */
    void putOnGround() const;

    /* What it wears in a slot, or an empty part. */
    [[nodiscard]] VehiclePart partIn(PartSlot slot) const;

    /* The parts it wears, and all that the game puts on vehicles of this model. They are written to `room`, and the
     * result is what was used of it. */
    [[nodiscard]] List<VehiclePart> fittingParts(List<VehiclePart> room) const;

    /* All that it wears, also in slots without a name in PartSlot. They are written to `room`, and the result is what
     * was used of it. */
    [[nodiscard]] List<VehiclePart> parts(List<VehiclePart> room) const;

    /* Puts a part on, in place of what is in its slot. */
    void fit(const VehiclePart &part) const;
    void takeOff(PartSlot slot) const;

    /* Makes it wear exactly these parts, such as the ones that another vehicle of this model had. */
    void wear(List<const VehiclePart> parts) const;

    static constexpr auto seatNeeds = listOf<addresses::vehicleData, addresses::vehicleRiders, addresses::entityObject>;
    static constexpr auto engineNeeds = listOf<natives::vehicleSetEngineHealth, natives::vehicleSetSmoking,
                                               natives::vehicleStartEngine, natives::vehicleKeepEngine>;
    static constexpr auto repairNeeds =
        listOf<engineNeeds, invincibleNeeds, natives::vehicleSetBodyHealth, natives::vehicleSetTankHealth,
               natives::vehicleFixPart, natives::vehicleFixAll>;
    static constexpr auto partNeeds =
        listOf<natives::vehiclePartAdd, natives::vehiclePartRemove, addresses::vehicleLook, addresses::vehicleParts,
               addresses::vehicleVariants, addresses::assetMemory, addresses::entityObject>;
};

/* --- New vehicles ---------------------------------------------------------------------------- */

/* One of the ready-made looks of a model: its paint, wheels and other parts. */
struct VehicleVariant {
    static constexpr uint32_t whole = 0xffffffff; /* a detail: the variant is a model by itself */

    uint32_t variant = 0; /* 0 for a random look */
    uint32_t detail = 0;  /* 0 for none */
};

/* The parts of a look that is a model by itself, for putting them on a vehicle that is there already. They are written
 * to `room`, and the result is what was used of it. */
List<VehiclePart> partsOf(const VehicleVariant &look, List<VehiclePart> room);

struct VehicleRequest {
    VehicleModel model = VehicleModel::None;
    Vec3 position; /* of the wheels */
    Vec3 forward;
    VehicleVariant look;
    bool inTheAir = false; /* or else it is set on the ground */
};

enum class VehicleResult : uint8_t {
    Made,
    NotLoaded, /* the model did not load in time */
    Refused,   /* the game did not make it, as when there are too many vehicles */
};

/* The vehicle is empty unless it was made. */
using VehicleReady = void (*)(const Vehicle &vehicle, VehicleResult result);

/* Loads the model and makes the vehicle, which takes some frames. Returns false while it still works on another one. */
bool requestVehicle(const VehicleRequest &request, VehicleReady ready);

inline constexpr auto vehicleNeeds = listOf<modelNeeds, natives::entityKeep, natives::vehicleOnGround,
                                            addresses::vehicleCreate, addresses::entityLists, addresses::entityHandle>;

} // namespace ol
