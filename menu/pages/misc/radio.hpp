#pragma once

#include "common/fixed_list.hpp"

/* The radio stations of the game, and asking the radio of the player for one. */

/* A station, by the hash of its name, which is also the key of the text with it. */
using StationId = uint32_t;

inline constexpr int32_t mostStations = 40;

/* The stations that a player can choose, in the order of the game. */
ol::List<const StationId> stations();

/* The game's data about a station, or 0. Use it within the same frame only. */
uintptr_t stationData(StationId station);

/* Puts a station that the game keeps for itself on the radio wheel, or takes it off again. The player can only tune to
 * one that is on it. */
bool setOnTheWheel(StationId station, bool isShown);

/* Stations stand on the wheel by this number, the lowest first. Returns the one from before. */
uint32_t moveOnTheWheel(StationId station, uint32_t order);

/* The texts of the game with the names of the stations. */
ol::TextFile stationTexts();

/* The number that the sounds of a station have, or 0. */
uint16_t soundNumberOf(StationId station);

/* What the player hears, or 0. */
StationId stationNow();

/* The vehicle or person whose radio the player hears. */
ol::Entity radioOwner();

/* What a radio should do, as the scripts of the game ask for it. */
struct RadioRequest {
    enum class Power : uint32_t { AsItIs = 0, On = 1, Off = 2 };

    uint64_t scriptHeader = 0;
    uint32_t priority = 4; /* the same as a choice on the radio wheel, so that the wheel still works */
    StationId station = 0; /* 0 for the one that was on last */
    uint32_t tracks = 0;
    uint32_t source = 0;
    uint32_t track = 0;
    Power power = Power::On;
    Power sound = Power::On;
    int32_t unknown1 = -1;
    int32_t unknown2 = -1;
    bool flags[6] = {true, false, false, true, true, false}; /* as the game sets them */
    uint8_t unknown3[2] = {};
};

static_assert(offsetof(RadioRequest, flags) == 0x2c, "it must match the game");

/* These return false when there is no radio to use. */
bool askRadio(RadioRequest request);
bool askHeadphones(RadioRequest request);

/* Tells the player when there is no radio. */
bool tuneRadio(StationId station);

inline constexpr auto radioNeeds =
    ol::listOf<menu::natives::radioRequest, menu::natives::headphonesRequest, menu::natives::radioStation,
               menu::addresses::radioStations, menu::values::stationSettings, ol::natives::pedVehicle>;
