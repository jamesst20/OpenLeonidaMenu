#include "misc/mission_control.hpp"

#include "common/game_table.hpp"

using namespace ol;

namespace {

constexpr uint32_t pauseMenu = textKeyOf("pause_menu");

struct CommandInfo {
    uint32_t action = 0; /* what the row of the pause menu tells the scripts */
    uint32_t field = 0;  /* tells the pause menu whether to show that row */
};

/* In the order of MissionCommand. */
constexpr CommandInfo commands[] = {
    {},
    {.action = 0x1ba4ef77, .field = scriptNameOf("_restartStageEnabled")},
    {.action = textKeyOf("RestartInstancedMission"), .field = scriptNameOf("_restartMissionEnabled")},
    {.action = 0xb0d1f534, .field = scriptNameOf("_skipStageEnabled")},
    {.action = textKeyOf("QuitInstancedMission"), .field = scriptNameOf("_quitMissionEnabled")},
};

struct ChosenRow {
    uint32_t event = textKeyOf("ITEM_SELECTED");
    int32_t index = 0;
    uint32_t action = 0;
    uint32_t unknown = 0;
    uint64_t data = 0;
};

static_assert(sizeof(ChosenRow) == 24, "an event must match the game");

/* Without a listener the game would keep the event for the next one. */
bool isAnyoneListening() {
    constexpr uintptr_t listenersField = 0x40;
    struct Listener {
        uint32_t key;
        uint32_t function;
        uint32_t thread;
    };
    const uintptr_t events = memory::readPointer(menu::addresses::menuEvents.get());
    return events != 0 && GameTable<Listener>(events + listenersField).find(pauseMenu).key == pauseMenu;
}

} // namespace

const char *MissionControl::reasonAgainst(MissionCommand command) const {
    return reasons_[static_cast<int32_t>(command)];
}

void MissionControl::read() {
    constexpr const char *notOffered = "The game does not offer this now";
    const bool isRunning = isAnyMissionRunning();
    const bool isListening = isAnyoneListening();
    const ScriptData offer = ScriptData::find(scriptNameOf("QuitInstancedMission"));
    for (int32_t i = 1; i < commandCount; i++) {
        /* A part can only be skipped after failing it, so that needs the word of the game. */
        const bool isOffered = offer ? offer.isOn(commands[i].field) : i != static_cast<int32_t>(MissionCommand::Skip);
        if (!isRunning) {
            reasons_[i] = "No mission is running";
        } else {
            reasons_[i] = isListening && isOffered ? nullptr : notOffered;
        }
    }
}

void MissionControl::use(MissionCommand command, const char *question, const char *text) {
    read();
    if (const char *const reason = reasonAgainst(command)) {
        showProblem(reason);
    } else {
        ask(question, text, [this, command] { start(command); });
    }
}

void MissionControl::start(MissionCommand command) {
    read();
    if (const char *const reason = reasonAgainst(command)) {
        showProblem(reason);
    } else {
        waited_ = 0;
        isWaiting_ = true;
        exchangeWanted(command);
    }
}

MissionCommand MissionControl::exchangeWanted(MissionCommand command) {
    MissionCommand before = MissionCommand::None;
    __atomic_exchange(&wanted_, &command, &before, __ATOMIC_ACQ_REL);
    return before;
}

void MissionControl::update() {
    constexpr uint32_t readFrames = 15;
    constexpr int32_t mostFrames = 60; /* without a HUD nothing is sent, and later it would come as a surprise */
    if (frameNumber() % readFrames == 0) {
        read();
    }
    if (isWaiting_ && ++waited_ > mostFrames) {
        isWaiting_ = false;
        if (exchangeWanted(MissionCommand::None) != MissionCommand::None) {
            showProblem("The game did not take it. Try again.");
        }
    }
}

void MissionControl::send() {
    const MissionCommand command = exchangeWanted(MissionCommand::None);
    const uintptr_t events = memory::readPointer(menu::addresses::menuEvents.get());
    if (command == MissionCommand::None || events == 0) {
        return;
    }
    const ChosenRow row = {.action = commands[static_cast<int32_t>(command)].action};
    menu::addresses::menuEventSend.function<void(uintptr_t events, uint32_t menu, const ChosenRow &row)>()(
        events, pauseMenu, row);
}

void MissionControl::reset() {
    exchangeWanted(MissionCommand::None);
    isWaiting_ = false;
    for (const char *&reason : reasons_) {
        reason = "No mission is running";
    }
}
