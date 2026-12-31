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

bool isInMission() {
    return static_cast<bool>(ScriptData::find(scriptNameOf("QuitInstancedMission")));
}

const char *MissionControl::reasonAgainst(MissionCommand command) const {
    return reasons_[static_cast<int32_t>(command)];
}

/* Only the word of the game counts. Most missions have nothing that would listen to these commands. */
void MissionControl::read() {
    const ScriptData offer = ScriptData::find(scriptNameOf("QuitInstancedMission"));
    const char *reason = "No mission is running";
    if (offer) {
        reason = "The game does not offer this now";
    } else if (isAnyMissionRunning()) {
        reason = "The game does not offer this in this mission";
    }
    const bool isListening = isAnyoneListening();
    offered_ = 0;
    for (int32_t i = 1; i < commandCount; i++) {
        const bool isOffered = isListening && offer.isOn(commands[i].field);
        offered_ |= isOffered ? 1U << static_cast<uint32_t>(i) : 0U;
        reasons_[i] = isOffered ? nullptr : reason;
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
        step_ = Step::Sending;
        offeredBefore_ = offered_;
        lastPlace_ = Player::current().position();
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
    if (frameNumber() % readFrames == 0) {
        read();
    }
    if (step_ != Step::Idle) {
        waited_++;
        watch();
    }
}

/* The game does not say whether it did what it was told, so this looks for what changes then. */
void MissionControl::watch() {
    constexpr int32_t mostSending = 60; /* without a HUD nothing is sent, and later it would come as a surprise */
    constexpr int32_t mostReacting = 300;
    constexpr float leastJump = 5.0F;
    const Vec3 place = Player::current().position();
    const bool hasJumped = place.distance(lastPlace_) > leastJump;
    lastPlace_ = place;
    if (step_ == Step::Sending && waited_ > mostSending) {
        const bool isUnsent = exchangeWanted(MissionCommand::None) != MissionCommand::None;
        step_ = isUnsent ? Step::Idle : Step::Reacting;
        if (isUnsent) {
            showProblem("The game did not take it. Try again.");
        }
    } else if (hasJumped || offered_ != offeredBefore_) {
        step_ = Step::Idle;
        exchangeWanted(MissionCommand::None); /* it would be for something else by now */
    } else if (waited_ > mostReacting) {
        step_ = Step::Idle;
        showProblem("The game did not react to it.");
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
    step_ = Step::Idle;
    for (const char *&reason : reasons_) {
        reason = "No mission is running";
    }
}
