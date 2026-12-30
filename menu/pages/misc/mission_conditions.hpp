#pragma once

#include "misc/mission_list.hpp"

/* What a mission waits for, as far as it is known here: the hours of the day and who the player is. */
class MissionConditions {
  public:
    static MissionConditions of(const MissionPart &part);

    /* Whether it has any. */
    explicit operator bool() const { return hasHours_ || !(allowsJason_ && allowsLucia_); }

    [[nodiscard]] bool hasHours() const { return hasHours_; }
    [[nodiscard]] int32_t firstHour() const { return firstHour_; }

    [[nodiscard]] bool fitsHour() const;
    [[nodiscard]] bool fitsCharacter() const;

    /* "Lucia, 17:00 to 10:00" */
    void write(ol::TextWriter &out) const;

    /* What is wrong now, such as "needs Lucia". Nothing when it all fits. */
    void writeProblem(ol::TextWriter &out) const;

  private:
    void readCharacters(uintptr_t condition);
    void readHours(uintptr_t condition);
    [[nodiscard]] const char *onlyCharacter() const;

    bool allowsJason_ = true;
    bool allowsLucia_ = true;
    bool hasHours_ = false;
    int32_t firstHour_ = 0;
    int32_t endHour_ = 0; /* the first one that is too late; less than the other one for a mission at night */
};

inline constexpr auto missionConditionNeeds =
    ol::listOf<missionNeeds, menu::addresses::missionNeedsCharacter, menu::addresses::missionNeedsHour,
               menu::addresses::characterOf, ol::addresses::playerPed, ol::addresses::clock>;
