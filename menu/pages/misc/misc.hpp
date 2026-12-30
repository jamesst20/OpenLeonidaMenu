#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

extern const Rows hudRows;
extern const Rows slowMenuRows;
extern const ol::Feature miscFeature;

/* Missions: what the game says about each of them, and doing one again */
extern const ol::Page missionsPage;
extern const ol::Feature missionsFeature;

/* Does what the game asks for in the middle of a scene, such as pressing a button many times. */
extern bool quickEventAssist;
extern const ol::Feature quickEventsFeature;

inline constexpr auto quickEventNeeds =
    ol::listOf<menu::natives::buttonHold, menu::addresses::buttonPrompts, menu::addresses::scenePrompt,
               menu::addresses::stickPrompts, menu::addresses::buttonNames, menu::addresses::buttonNamesLock,
               ol::addresses::inventoryLock, ol::addresses::lockEnter, ol::addresses::lockLeave>;

/* Numbers on the screen: the frame rate beside the minimap. */
extern const ol::Page overlayPage;
extern const ol::Feature overlayFeature;

/* Radio & my music: in vehicles, and through headphones on foot */
extern const ol::Page radioPage;
extern const ol::Feature radioFeature;

/* Map Menu: the minimap and the undiscovered part of the map */
extern const Rows revealMapRows;
extern const Rows mapRows;
extern const ol::Feature mapFeature;

/* ESP Menu: marks people and vehicles around the player */
extern const ol::Page espPage;
extern const ol::Feature espFeature;

/* Inspector Menu: what something in the world is */
extern const ol::Page inspectorPage;
extern const ol::Feature inspectorFeature;
ol::Entity inspectedEntity(); /* or an empty one */

/* Camera: other views on the player */
extern const Rows cameraRows;
extern const ol::Feature cameraFeature;

/* Player Camera: field of view, first person and the camera behind vehicles */
extern const Rows myViewRows;
extern const ol::Feature playerCameraFeature;

/* Only one of the views is on at a time. */
void chooseView(const ol::Item &item);

inline constexpr auto cameraNeeds =
    ol::listOf<menu::natives::cameraCreate, menu::natives::cameraDestroy, menu::natives::cameraRender,
               menu::natives::cameraActivate, menu::natives::cameraSetPosition, ol::natives::cameraPosition,
               ol::addresses::cameraForward>;

/* Looks at the player from the front. The right stick turns and zooms. */
extern bool wardrobeCam;

inline constexpr ol::Item wardrobeCamItem =
    ol::Toggle("Wardrobe camera", wardrobeCam)
        .foundBy("cam")
        .onChange(chooseView)
        .needs(ol::needs<cameraNeeds, menu::natives::cameraLookAt, ol::rayNeeds>)
        .about("Shows you from the front; the right stick turns the camera and zooms in");

/* Effects Menu: colours and light of the picture */
extern const Rows pictureRows;
extern const ol::Feature effectsFeature;

/* Clean Picture: takes away what the game puts over the picture */
extern const Rows cleanPictureRows;
extern const ol::Feature cleanPictureFeature;

/* View & Camera and Screen Effects */
extern const Rows shakeRows;
extern const Rows screenEffectRows;
extern const ol::Feature viewFeature;

/* Night vision while the player aims on foot. */
extern bool aimNightVision;

inline constexpr auto effectNeeds =
    ol::listOf<menu::natives::screenEffect, menu::natives::screenEffectStrength, menu::natives::screenEffectClear>;
