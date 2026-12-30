#pragma once

#include "misc/mission_conditions.hpp"

/* Lets the game offer a finished mission again. It starts and ends the mission itself, as it did the first time, so
 * until then the mission counts as not done. */
class MissionReplay {
  public:
    void start(const MissionPart &part);

    /* Why it could not be offered again now, or nullptr. */
    [[nodiscard]] const char *reasonAgainst(const MissionPart &part) const;

    void putBack();

    /* Whether that would mark the mission as done, which only fits the save it is replayed in. */
    [[nodiscard]] bool marksAsDone() { return isUndone() && !readPart().isRunning; }

    /* Notices when the mission is over. */
    void update();

    [[nodiscard]] bool isPending() const { return pending_[RecordField] != 0; }
    [[nodiscard]] bool isUndone() const { return pending_[UndoneField] != 0; }
    void writeStatus(ol::TextWriter &out);

    /* It is saved, because the game may save the mission as it is now. */
    [[nodiscard]] constexpr ol::List<uint32_t> saved() { return pending_; }

  private:
    enum Field : uint8_t { RecordField, UndoneField, FieldCount };

    const MissionPart &readPart();
    void forget();

    uint32_t pending_[FieldCount] = {};
    MissionPart part_;
    bool hasRun_ = false;
};

inline constexpr auto replayNeeds = ol::listOf<missionConditionNeeds, menu::natives::missionScriptSwitch,
                                               menu::natives::missionFlagSet, menu::natives::missionFlagClear>;
