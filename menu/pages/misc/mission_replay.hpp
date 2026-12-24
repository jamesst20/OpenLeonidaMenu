#pragma once

#include "misc/mission_list.hpp"

/* Lets the game offer a finished mission again. It starts and ends the mission itself, as it did the first time, so
 * until then the mission counts as not done. */
class MissionReplay {
  public:
    void start(const MissionPart &part);
    void putBack();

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

inline constexpr auto replayNeeds = ol::listOf<missionNeeds, menu::natives::missionScriptSwitch,
                                               menu::natives::missionFlagSet, menu::natives::missionFlagClear>;
