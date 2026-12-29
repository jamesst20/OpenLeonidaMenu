#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

extern const Rows wantedRows;
extern const Rows policeRows;
extern const ol::Feature wantedFeature;

/* Nobody minds the player, and nothing is a crime. */
extern bool incognito;
inline constexpr auto incognitoNeeds =
    ol::listOf<ol::Player::wantedNeeds, menu::natives::peopleIgnore, menu::natives::policeIgnore,
               menu::natives::crimesIgnore, menu::natives::pedIgnoreEvents, menu::natives::alarmsClear,
               menu::natives::alarmsOff, menu::natives::angerOff, ol::nearbyNeeds>;
