#pragma once

#include "ol/hash.hpp"
#include "ol/types.hpp"

/* The parts of vehicles, as a garage sells them. Vehicle::fit() puts one on. */

namespace ol {

/* Where a part goes. The game has many more: these are the ones that a player may want to change. */
enum class PartSlot : uint32_t {
    None = 0,

    /* Performance */
    Engine = textKeyOf("engine"),
    BoatEngine = textKeyOf("engine_boat"),
    Induction = textKeyOf("induction"),
    Transmission = textKeyOf("transmission"),
    Boost = textKeyOf("boost"),
    Brakes = textKeyOf("brakes"),
    Suspension = textKeyOf("suspension"),
    FrontSuspension = textKeyOf("suspension_front"),
    RearSuspension = textKeyOf("suspension_rear"),
    SuspensionSetup = 0x8a4a3454,

    /* Wheels */
    Rims = textKeyOf("rims"),
    RearRims = textKeyOf("rims_rear"),
    RimSize = textKeyOf("wheel_rim_size"),
    RimColour = 0xe3bfb1ac,
    RimLayout = 0x9377c44b,
    RimFinish = 0x69916bd7,
    Tyres = 0x90c4ff07,
    TyreLetters = textKeyOf("tyres_sidewall_sticker"),
    TyreShape = textKeyOf("tyres"),
    RearTyreShape = textKeyOf("tyres_rear"),
    BrakeDiscs = textKeyOf("brakediscs"),
    RearBrakeDiscs = textKeyOf("brakediscs_rear"),
    Calipers = textKeyOf("calipers"),
    FrontCalipers = textKeyOf("calipers_front"),
    RearCalipers = textKeyOf("calipers_rear"),
    CaliperColour = textKeyOf("respray_wheel_brake_caliper"),
    Sprocket = textKeyOf("sprocket"),

    /* Body */
    BodyKit = textKeyOf("body_kit"),
    FrontBumper = textKeyOf("bumper_f"),
    RearBumper = textKeyOf("bumper_r"),
    Canards = textKeyOf("bumper_f_canards"),
    Bullbars = textKeyOf("bullbars"),
    Splitter = textKeyOf("splitter"),
    SkirtSplitter = textKeyOf("skirt_splitter"),
    Skirts = textKeyOf("skirts"),
    Sidesteps = textKeyOf("sidesteps"),
    Diffuser = textKeyOf("diffuser"),
    Skidplate = textKeyOf("skidplate"),
    Exhaust = textKeyOf("exhaust"),
    ExhaustFinish = 0xa4148d12,
    ExhaustFlame = textKeyOf("exhaust_vfx"),
    Bonnet = textKeyOf("bonnet"),
    BonnetCatches = textKeyOf("bonnet_catches"),
    Intakes = textKeyOf("intakes"),
    Snorkel = textKeyOf("snorkel"),
    Grill = textKeyOf("grill"),
    Wings = textKeyOf("wings"),
    Mirrors = textKeyOf("wing_mirrors"),
    MirrorFinish = 0x0d18aab9,
    Doors = textKeyOf("doors"),
    FrontDoors = textKeyOf("doors_front"),
    Roof = textKeyOf("roof"),
    RoofScoops = textKeyOf("roof_scoops"),
    RoofRack = textKeyOf("roof_attachments"),
    RoofAccessories = textKeyOf("roof_accessories"),
    Spoiler = textKeyOf("spoiler"),
    Boot = textKeyOf("boot"),
    Truckbed = textKeyOf("truckbed"),
    TruckbedAccessories = textKeyOf("truckbed_accessories"),
    TruckbedExtras = textKeyOf("truckbed_extras"),
    WheelieBar = textKeyOf("wheelie_bar"),

    /* Motorcycles */
    Handlebars = textKeyOf("bike_handlebars"),
    Handguards = textKeyOf("bike_handguards"),
    Forks = textKeyOf("bike_forks"),
    Windshield = textKeyOf("bike_windshield"),
    FrontMudguard = textKeyOf("bike_mudguard_f"),
    RearMudguard = textKeyOf("bike_mudguard_r"),
    FrontFairing = textKeyOf("bike_fairing_front"),
    RearFairing = textKeyOf("bike_fairing_rear"),
    Sumpguard = textKeyOf("bike_sumpguard"),
    Sissybar = textKeyOf("bike_sissybar"),
    Saddlebags = textKeyOf("bike_rear_extras"),
    FuelTank = textKeyOf("fuel_tank"),

    /* Lights and windows */
    Headlights = 0xdba01671,
    HeadlightTint = textKeyOf("light_tint_front"),
    TailLightTint = textKeyOf("light_tint_rear"),
    FrontNeonColour = 0x52b492a1,
    SideNeonColour = 0xd0a6f538,
    RearNeonColour = 0x15ceb2aa,
    FrontLights = textKeyOf("lights_front"),
    RoofLights = textKeyOf("lights_roof"),
    TruckbedLights = textKeyOf("lights_truckbed"),
    Windows = textKeyOf("windows"),
    WindowTint = textKeyOf("window_tints"),
    WindowShade = 0x8fa5bfc6,
    Sunstrip = textKeyOf("stickers_windscreen_sunstrip"),

    /* Paint and stickers */
    PaintType = 0x1b060a0c,
    Respray = 0x45080836,
    BodyTrim = 0xd2d6addc,
    Livery = textKeyOf("livery"),
    Stripes = textKeyOf("livery_layer_2"),
    Badges = textKeyOf("badges"),
    WindscreenSticker = textKeyOf("stickers_windscreen_front"),
    RearWindowSticker = textKeyOf("stickers_windscreen_rear"),
    SideWindowSticker = textKeyOf("stickers_windows_side"),
    BumperSticker = textKeyOf("stickers_bumper_rear"),

    /* Extras */
    Aerials = textKeyOf("aerials"),
    Towing = textKeyOf("towing"),
    Towhook = textKeyOf("towhook"),
    FrontTowing = textKeyOf("towing_front"),
    TruckNuts = 0x050257b2,
    CurbFeelers = textKeyOf("curbfeelers"),
    DragChute = textKeyOf("drag_chute"),
    ClubPlaque = 0xa49e0f7d,
    Cargo = textKeyOf("cargo"),
    Horn = textKeyOf("horn"),

    /* Inside */
    SteeringWheel = textKeyOf("steering"),
    GearKnob = textKeyOf("interior_shifter_head"),
    Seats = textKeyOf("seats"),
    Rollcage = textKeyOf("interior_rollcage"),

    /* License plate */
    PlateDesign = textKeyOf("plate_front_rear"),
    PlateFrame = textKeyOf("plate_base"),
    PlatePosition = textKeyOf("plate_position"),
};

struct VehiclePart {
    uint32_t id = 0; /* 0 for none */
    PartSlot slot = PartSlot::None;
    uint32_t item = 0;  /* what the game describes it with */
    uint64_t kinds = 0; /* bits of the game: a plate for cars has others than the same one for motorcycles */

    explicit constexpr operator bool() const { return id != 0; }
    friend constexpr bool operator==(const VehiclePart &a, const VehiclePart &b) { return a.id == b.id; }
};

/* Enough room for all parts that fit a vehicle, and for those that it wears. */
inline constexpr int32_t mostFittingParts = 1536;
inline constexpr int32_t mostWornParts = 320;

/* The part with this id, or an empty one when the game has none. */
VehiclePart partOf(uint32_t id);

/* Every part for a slot, for any vehicle. They are written to `room`, and the result is what was used of it. This goes
 * through all parts of the game, so do it when a page opens and not in every frame. */
List<VehiclePart> partsIn(PartSlot slot, List<VehiclePart> room);

/* The same for several slots at once, which takes no longer than for one. */
List<VehiclePart> partsIn(List<const PartSlot> slots, List<VehiclePart> room);

/* In the player's language when the game has it, or else in English, or nullptr: many parts have no name. Do not keep
 * it, like any gameText. */
const char *nameOf(const VehiclePart &part);

} // namespace ol
