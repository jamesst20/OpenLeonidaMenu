#pragma once

#include "ol/ol.hpp"

enum class Character : uint8_t { Lucia, Jason };
inline constexpr Character allCharacters[] = {Character::Lucia, Character::Jason};
inline constexpr int32_t characterCount = ol::count(allCharacters);

enum class Skill : uint8_t { Strength, Cardio, Focus };
inline constexpr Skill allSkills[] = {Skill::Strength, Skill::Cardio, Skill::Focus};

/* Strength and cardio get worse after some time without training. */
constexpr bool hasWindow(Skill skill) {
    return skill != Skill::Focus;
}

struct SkillState {
    int32_t level = 0;    /* from 1 to mostLevelOf() */
    int32_t progress = 0; /* to the next level, in percent */
    int32_t window = 0;   /* time left to train, in percent */

    static constexpr int32_t mostLevel = 4; /* that everybody can reach */
};

/* The game has a fifth level only for the strength of Lucia. */
constexpr int32_t mostLevelOf(Character who, Skill skill) {
    const bool hasFifth = who == Character::Lucia && skill == Skill::Strength;
    return hasFifth ? SkillState::mostLevel + 1 : SkillState::mostLevel;
}

/* The fitness that the game keeps for one character. Get it anew in every frame. */
class Fitness {
  public:
    /* Searches a part of the game's memory, until the fitness of both characters is found. Call it every frame before
     * using of(). */
    static void search();
    static void forget();

    /* Empty before it is found. */
    static Fitness of(Character who);

    /* The one with the controller; the other one does not get hungry meanwhile. */
    static Fitness ofPlayed();

    explicit operator bool() const { return data_ != 0; }

    [[nodiscard]] SkillState read(Skill skill) const;
    void setLevel(Skill skill, int32_t level) const;
    void setProgress(Skill skill, int32_t percent) const;
    void setWindow(Skill skill, int32_t percent) const;

    /* What is left of the last meal and the last sleep, in percent. At 0 the game makes them hungry or tired. */
    [[nodiscard]] int32_t food() const;
    [[nodiscard]] int32_t rest() const;
    void setFood(int32_t percent) const;
    void setRest(int32_t percent) const;

    void setCondition(bool isTired, bool isHungry) const;
    void skipTrainingCooldown() const;

    /* What the game last made of the strength and the weight: the rating of muscle times four, plus the one of body
     * fat, each from 0 to 3. 16 for the enhanced muscle of Lucia. */
    [[nodiscard]] int32_t bodyType() const;
    /* Also changes what the fitness app shows, which the game only does some time later. */
    void setBodyType(int32_t type) const;

  private:
    constexpr Fitness(Character who, uintptr_t object, uintptr_t data) : object_(object), data_(data), who_(who) {}

    [[nodiscard]] uint32_t now() const;
    [[nodiscard]] int32_t levelOf(Skill skill) const;
    [[nodiscard]] int32_t pointsForLevel(Skill skill, int32_t level) const;
    [[nodiscard]] int32_t windowSeconds(Skill skill) const;
    [[nodiscard]] int32_t readProgress(Skill skill) const;
    [[nodiscard]] int32_t readWindow(Skill skill) const;
    void logTraining(Skill skill, int32_t points) const;
    void setTimer(uint32_t timer, uint32_t time) const;
    [[nodiscard]] int32_t leftOf(uint32_t timer, uint32_t seconds) const;
    void setLeft(uint32_t timer, uint32_t seconds, int32_t percent) const;

    uintptr_t object_;
    uintptr_t data_;
    Character who_;
};

inline constexpr auto fitnessNeeds =
    ol::listOf<menu::addresses::fitnessMemory, menu::natives::fitnessLevel, menu::natives::fitnessLevelChanged>;
