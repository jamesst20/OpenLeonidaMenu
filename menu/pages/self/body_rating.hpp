#pragma once

#include "common/parts.hpp"

#include "ol/ol.hpp"

/* The ratings of muscle and body fat that the fitness app shows for one of the story's characters. The game works them
 * out once a day, from the strength and from what was eaten, and keeps them as one body type: four ratings of muscle
 * times four of fat. Lucia has one more, with a muscle rating above Max that only goes with Low body fat. A chosen
 * rating is kept whatever the game works out. */
struct BodyRating {
    static constexpr int32_t ratings = 4;                      /* Low, Medium, High and Max */
    static constexpr int32_t enhancedType = ratings * ratings; /* only for Lucia */
    static constexpr int32_t types = enhancedType + 1;
    static constexpr int32_t noType = -1;

    int32_t muscle = 0; /* 0 for the game's own, then from Low on */
    int32_t fat = 0;

    constexpr bool operator==(const BodyRating &) const = default;

    /* The body type to keep when the game has this one, or `noType` to leave it to the game. A rating that was not
     * chosen stays the game's. */
    [[nodiscard]] constexpr int32_t typeWith(int32_t gameType) const {
        const bool isKnown = gameType >= 0 && gameType < types;
        if ((muscle == 0 && fat == 0) || ((muscle == 0 || fat == 0) && !isKnown)) {
            return noType;
        }
        const int32_t keptMuscle = muscle == 0 ? gameType / ratings : muscle - 1;
        if (keptMuscle == ratings) {
            return enhancedType; /* whatever the fat: the game has no name for any other */
        }
        const int32_t keptFat = fat == 0 ? gameType % ratings : fat - 1;
        return (keptMuscle * ratings) + keptFat;
    }
};

inline constexpr const char *bodyRatingNames[] = {"Game's own", "Low", "Medium", "High", "Max", nullptr};
inline constexpr const char *luciaMuscleNames[] = {
    "Game's own", "Low", "Medium", "High", "Max", "Max Enhanced", nullptr,
};

/* The body type that each character is to have, or `BodyRating::noType`: first Lucia, then Jason. The pages of the
 * characters decide it, as they know the fitness. */
extern int32_t keptBodyTypes[2];

inline constexpr auto bodyRatingNeeds = ol::listOf<ol::outfitNeeds, partListNeeds>;

/* Gives the player the build of the kept body type. The game does that only when it loads a save. */
extern const ol::Feature bodyRatingFeature;
