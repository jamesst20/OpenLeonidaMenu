#pragma once

#include "ol/ol.hpp"

/* Finer changes to the body of the story's characters than the game has parts for. They last until it restarts. */

enum class BodySlider : uint8_t {
    ChestFat,
    ChestMuscle,
    BreastSize,
    BreastHeight,
    BreastSpacing,
    BreastRoundness,
    Cleavage,
    ChestHeight,
    BellyFat,
    BellyMuscle,
    BellyRoundness,
    LoveHandles,
    LoveHandlesMuscle,
    HipFat,
    HipMuscle,
    HipWidth,
    HipHeight,
    ButtFat,
    ButtMuscle,
    ButtSize,
    ThighFat,
    ThighMuscle,
    CalfFat,
    CalfMuscle,
    ShoulderFat,
    ShoulderMuscle,
    UpperArmFat,
    UpperArmMuscle,
    Biceps,
    Triceps,
    ForearmFat,
    ForearmMuscle,
    BackFat,
    BackMuscle,
    NeckFat,
    NeckMuscle,
};
inline constexpr int32_t bodySliderCount = static_cast<int32_t>(BodySlider::NeckMuscle) + 1;

struct BodyChanges {
    int32_t sliders[bodySliderCount] = {}; /* in percent of the way from the normal body */
    int32_t fat = 0;                       /* added to every slider about fat */
    int32_t muscle = 0;                    /* and about muscle */
    int32_t size = 100;                    /* of the whole body, 100 for normal */

    constexpr int32_t &operator[](BodySlider slider) { return sliders[static_cast<int32_t>(slider)]; }
};

/* Of the character the player is now. */
extern BodyChanges bodyNow;

/* Which of the story's characters the player is: 0, 1, or `noCharacter` while they look like somebody else. */
inline constexpr int32_t characterCount = 2;
inline constexpr int32_t noCharacter = -1;
int32_t playerCharacter();

/* The same for a model. */
int32_t characterOf(uint64_t model);

inline bool isPlayerCharacter() {
    return playerCharacter() != noCharacter;
}

/* Call it when the player is about to get another body. The game only sets the values that the new one tells, so all
 * others would stay as they were. What the player chose with the sliders stays. */
void clearBodyShape();

extern const ol::Feature bodySlidersFeature;
