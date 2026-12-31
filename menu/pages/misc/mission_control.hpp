#pragma once

#include "common/script_data.hpp"
#include "misc/mission_list.hpp"

enum class MissionCommand : uint8_t { None, RestartCheckpoint, Restart, Skip, Quit };

/* Does what the game's pause menu can do in the middle of a mission, in the same way. */
class MissionControl {
  public:
    /* Asks the player first. */
    void use(MissionCommand command, const char *question, const char *text);

    /* Why the game would not do it now, or nullptr. */
    [[nodiscard]] const char *reasonAgainst(MissionCommand command) const;

    void update();

    /* On the thread that draws the HUD, where the pause menu does it too. */
    void send();

    void reset();

  private:
    static constexpr int32_t commandCount = static_cast<int32_t>(MissionCommand::Quit) + 1;

    enum class Step : uint8_t { Idle, Sending, Reacting };

    void read();
    void watch();
    void start(MissionCommand command);

    /* Returns the one from before. */
    MissionCommand exchangeWanted(MissionCommand command);

    const char *reasons_[commandCount] = {};
    MissionCommand wanted_ = MissionCommand::None; /* both threads use it */
    Step step_ = Step::Idle;
    int32_t waited_ = 0;
    uint32_t offered_ = 0; /* a bit for each command */
    uint32_t offeredBefore_ = 0;
    ol::Vec3 lastPlace_;
};

/* Whether the player is in a mission, and not only near the start of one. */
bool isInMission();

inline constexpr auto missionControlNeeds =
    ol::listOf<missionNeeds, scriptDataNeeds, menu::addresses::menuEvents, menu::addresses::menuEventSend>;
