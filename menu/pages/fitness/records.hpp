#pragma once

#include "ol/ol.hpp"

/*
 * What the game remembers about the two main characters: the levels of the phone's Fitness app, the strength, stamina
 * and focus of their bodies, and how well they get on. All of it is data that is part of the saved game.
 *
 * Nothing is kept between calls but the place of a record, which is checked again on each use. Ask only from the tick,
 * which has the lock of the scripts.
 */

namespace fitness {

enum class Who : uint8_t { Lucia, Jason };
inline constexpr int32_t people = 2;

enum class Skill : uint8_t { Strength, Stamina, Focus };
inline constexpr int32_t skills = 3;

/* --- Fitness app --- */

inline constexpr int32_t mostLevel = 4; /* the app counts from 1 */
inline constexpr int32_t weeksPerLevel = 3;

/* A person's record in the memory of the game's scripts. Empty when it is not found, such as before the story has it. */
class AppRecord {
  public:
    static AppRecord of(Who who);

    explicit operator bool() const { return record_ != 0; }

    /* 1 to mostLevel, or 0 when it is not known. */
    [[nodiscard]] int32_t level(Skill skill) const;
    bool setLevel(Skill skill, int32_t level) const;

    /* Full weeks of training towards the next level. Not for Focus, which counts something else. */
    [[nodiscard]] int32_t weeks(Skill skill) const;

    /* This week's points, or for Focus all since the last level. */
    [[nodiscard]] int32_t points(Skill skill) const;

    /* Counts this week as full, and raises the level when it was the last one that it needed. */
    bool finishWeek(Skill skill) const;

    /* Gives all the points that the next level needs, but leaves the level itself to the game, which looks at them after
     * a training. Returns false when there is no next level. */
    bool prepareLevel(Skill skill) const;

    /* The time in which the next training still counts does not run out. */
    void keepTrainingOpen() const;

    /* The next training may start at once. */
    void endBreaks() const;

  private:
    void clearAmounts(Skill skill) const;
    bool addPoints(Skill skill, int32_t points) const;
    template <typename Change> void changeTimes(int32_t first, int32_t last, Change change) const;

    uintptr_t record_ = 0;
    int32_t now_ = 0; /* the game's time in seconds */
};

inline constexpr auto appNeeds = ol::listOf<menu::addresses::scriptMemory, menu::addresses::scriptMemorySize>;

/* --- Body --- */

inline constexpr int32_t mostBody = 100;

/* -1 when it is not known. */
int32_t bodyOf(Who who, Skill skill);
bool setBody(Who who, Skill skill, int32_t value);

/* Also in the statistics, so that it stays. Returns false in a game where that is not known. */
bool keepBody(Who who, Skill skill, int32_t value);

inline constexpr auto bodyNeeds = ol::listOf<menu::addresses::personStats>;

/* --- Relationship --- */

inline constexpr int32_t mostRelationship = 100;

/* -1 when it is not known. */
int32_t relationship();

/* Returns false while the story holds it. */
bool setRelationship(int32_t value);

/* The same in the way of the game, also while the story holds it. Call the second one some frames later. */
bool changeRelationship(int32_t value);
void settleRelationship(int32_t value);

inline constexpr auto relationshipNatives =
    ol::listOf<menu::natives::relationshipSetPoints, menu::natives::relationshipSetTier,
               menu::natives::relationshipSetMax, menu::natives::relationshipSetMin>;

inline constexpr auto relationshipNeeds = ol::listOf<menu::addresses::relationship>;

} // namespace fitness
