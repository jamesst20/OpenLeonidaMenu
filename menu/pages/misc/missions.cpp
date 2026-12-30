#include "misc/misc.hpp"

#include "common/map_mark.hpp"
#include "misc/mission_conditions.hpp"
#include "misc/mission_control.hpp"
#include "misc/mission_list.hpp"
#include "misc/mission_replay.hpp"
#include "teleport/teleport.hpp"

using namespace ol;

namespace {

struct StateInfo {
    const char *name = "";
    Icon icon;
    MissionState state = MissionState::Unknown;
};

/* In the order of the page. */
constexpr StateInfo states[] = {
    {.name = "Running", .icon = {.texture = icons::clock, .color = 0x4da6ff}, .state = MissionState::Running},
    {.name = "Available", .icon = {.texture = icons::star, .color = 0xffd24d}, .state = MissionState::Available},
    {.name = "Not offered now", .icon = {.texture = icons::starOutline}, .state = MissionState::Paused},
    {.name = "Done", .icon = {.texture = icons::check, .color = 0x5fd35f}, .state = MissionState::Done},
    {.name = "Locked", .icon = {.texture = icons::lock, .color = 0x9a9a9a}, .state = MissionState::Locked},
    {.name = "Not known", .icon = {.texture = icons::eye, .color = 0x9a9a9a}, .state = MissionState::Unknown},
};

const char *nameOf(MissionState state) {
    for (const StateInfo &info : states) {
        if (info.state == state) {
            return info.name;
        }
    }
    return "";
}

MissionList list; /* of the group that is open */
Mission chosen;
MissionConditions conditions;        /* of the chosen one */
const char *replayProblem = nullptr; /* why the chosen one cannot be replayed, or nullptr */
MapMark startMark;
MissionReplay replay;
MissionControl control;

void startReplay() {
    static MissionPart part; /* another program may open the page of another mission meanwhile */
    part = chosen.part;
    ask("Replay this mission?", "It counts as not done until you finish it. Make a save of your own first.",
        [] { replay.start(part); });
}

/* On foot, because many missions start inside a building. */
class WayToStart {
  public:
    void begin(const Vec3 &start) {
        constexpr int32_t atOnce = 16;
        start_ = start;
        frames_ = 0;
        isGoing_ = true;
        const Player player = Player::current();
        if (player.vehicle()) {
            menu::natives::pedLeaveVehicle.call(player, 0, atOnce);
        }
    }

    void update() {
        constexpr int32_t mostFrames = 60; /* to get out */
        if (isGoing_ && (!Player::current().vehicle() || ++frames_ > mostFrames)) {
            isGoing_ = false;
            teleportToMark(start_);
        }
    }

    void reset() { isGoing_ = false; }

  private:
    Vec3 start_;
    int32_t frames_ = 0;
    bool isGoing_ = false;
};

WayToStart wayToStart;

void goToStart() {
    Vec3 start;
    if (findStart(chosen.part, start)) {
        wayToStart.begin(start);
    } else {
        showProblem("The game has no place for the start of this mission.");
    }
}

void markStart() {
    Vec3 start;
    if (findStart(chosen.part, start)) {
        startMark.show(start);
        showHelp("Its start is on your map.");
    } else {
        showProblem("The game has no place for the start of this mission.");
    }
}

void putBack() {
    if (replay.marksAsDone()) {
        ask("Mark the mission as done?", "Only do this in the save that you replay it in.", [] { replay.putBack(); });
    } else {
        replay.putBack();
    }
}

void readChosen() {
    replayProblem = replay.reasonAgainst(readAgain(chosen.part));
}

const char *whyKeepTime() {
    return conditions.fitsHour() ? "The time is right already" : nullptr;
}

constexpr Item missionItems[] = {
    Info("Status", [](TextWriter &out) { out.append(MenuText{nameOf(readAgain(chosen.part).state())}); })
        .needs(needs<missionNeeds>)
        .about("Whether the game offers this mission now"),
    Info("Number in the story",
         [](TextWriter &out) {
             if (chosen.number > 0) {
                 out.append(chosen.number);
             } else {
                 out.write("none");
             }
         })
        .about("Its place in the order of the story"),
    Info("Needs", [](TextWriter &out) { conditions.write(out); })
        .needs(needs<missionConditionNeeds>)
        .shownWhile([] { return static_cast<bool>(conditions); })
        .about("Who has to go there, and between which hours"),
    Section("Its start"),
    Action("Go to its start", goToStart)
        .icon(icons::pin)
        .needs(needs<missionNeeds, Player::teleportNeeds, menu::natives::pedLeaveVehicle>)
        .about("You get out of your vehicle first"),
    Action("Mark its start on the map", markStart)
        .needs(needs<missionNeeds, mapMarkNeeds>)
        .about("Then you can find it on the map"),
    Action("Remove the mark", [] { startMark.hide(); })
        .needs(needs<mapMarkNeeds>)
        .about("Takes the mark off the map again"),
    Action("Set the clock for it", [] { World::setTime({.hour = conditions.firstHour()}); })
        .needs(needs<missionConditionNeeds, World::timeNeeds>)
        .shownWhile([] { return conditions.hasHours(); })
        .disabledFor(whyKeepTime)
        .about("Changes the time of day to when it opens"),
    Section("Replay"),
    Action("Offer it again", startReplay)
        .icon(icons::clock)
        .needs(needs<replayNeeds>)
        .disabledFor([] { return replayProblem; })
        .about("A test: it counts as not done until you finish it; make a save of your own first"),
};

Page missionPages[MissionList::most];
Item rows[MissionList::most + count(states)];
char headings[count(states)][32];

void openMission(const Page &page) {
    chosen = list.missions()[static_cast<int32_t>(&page - missionPages)];
    conditions = areKnown(needs<missionConditionNeeds>) ? MissionConditions::of(chosen.part) : MissionConditions();
    readChosen();
}

/* One heading for each state, with its missions below it. */
List<const Item> writeRows() {
    const List<const Mission> missions = list.missions();
    int32_t used = 0;
    for (int32_t i = 0; i < count(states); i++) {
        const int32_t heading = used++;
        for (int32_t mission = 0; mission < missions.size(); mission++) {
            if (missions[mission].part.state() == states[i].state) {
                Page &page = missionPages[mission];
                page = {.title = Name{missions[mission].title}, .items = missionItems, .opened = openMission};
                rows[used++] = Submenu(page.title, page).icon(states[i].icon.texture, states[i].icon.color);
            }
        }
        const int32_t size = used - heading - 1;
        if (size == 0) {
            used--;
            continue;
        }
        TextWriter(headings[i]).append(states[i].name, " (", size, ")");
        rows[heading] = Section(headings[i]);
    }
    return {rows, used};
}

constexpr Item nothing[] = {Info("Nothing", [](TextWriter &out) { out.write("known by the game"); })};

struct Group {
    const char *name;
    MissionKind kind;
    uint32_t icon;
};

constexpr Group groups[] = {
    {.name = "Story", .kind = MissionKind::Story, .icon = icons::star},
    {.name = "Contacts & strangers", .kind = MissionKind::Contacts, .icon = icons::people},
    {.name = "Races & challenges", .kind = MissionKind::Races, .icon = icons::raceFlag},
    {.name = "Activities", .kind = MissionKind::Activities, .icon = icons::golf},
};

Page groupPages[count(groups)];

void openGroup(const Page &page) {
    const auto index = static_cast<int32_t>(&page - groupPages);
    list.read(groups[index].kind);
    const List<const Item> items = writeRows();
    groupPages[index].items = items.size() > 0 ? items : List<const Item>(nothing);
}

template <int32_t index> constexpr Item groupItem() {
    return Submenu(groups[index].name, groupPages[index]).icon(groups[index].icon).needs(needs<missionNeeds>);
}

template <MissionCommand command> constexpr const char *whyNot() {
    return control.reasonAgainst(command);
}

template <MissionCommand command> void askToUse() {
    switch (command) {
    case MissionCommand::RestartCheckpoint:
        control.use(command, "Go back to the checkpoint?", "What you did since the last checkpoint is lost.");
        break;
    case MissionCommand::Restart:
        control.use(command, "Restart this mission?", "It starts from its beginning. What you did in it is lost.");
        break;
    case MissionCommand::Skip:
        control.use(command, "Skip this section?", "The mission goes on with its next part.");
        break;
    case MissionCommand::Quit:
        control.use(command, "Quit this mission?", "What you did in it is lost. You can start it again later.");
        break;
    default:
        break;
    }
}

constexpr Item items[] = {
    groupItem<0>(),
    groupItem<1>(),
    groupItem<2>(),
    groupItem<3>(),
    Section("Current mission"),
    Action("Restart from checkpoint", askToUse<MissionCommand::RestartCheckpoint>)
        .icon(icons::clock)
        .needs(needs<missionControlNeeds>)
        .disabledFor(whyNot<MissionCommand::RestartCheckpoint>)
        .about("Goes back to the last checkpoint of the mission"),
    Action("Restart mission", askToUse<MissionCommand::Restart>)
        .needs(needs<missionControlNeeds>)
        .disabledFor(whyNot<MissionCommand::Restart>)
        .about("Starts the mission from its beginning"),
    Action("Skip this section", askToUse<MissionCommand::Skip>)
        .needs(needs<missionControlNeeds>)
        .disabledFor(whyNot<MissionCommand::Skip>)
        .about("Only when the game offers it, such as after failing it several times"),
    Action("Quit mission", askToUse<MissionCommand::Quit>)
        .needs(needs<missionControlNeeds>)
        .disabledFor(whyNot<MissionCommand::Quit>)
        .about("Leaves the mission, which you can start again later"),
    Section("Replay"),
    Info("Replayed mission", [](TextWriter &out) { replay.writeStatus(out); })
        .needs(needs<replayNeeds>)
        .about("Pick a mission above that is done to replay it"),
    Action("Put it back as it was", putBack)
        .needs(needs<replayNeeds>)
        .about("Ends the replay, and the mission counts as done again"),
    Section("Help"),
    Toggle("Help with button prompts", quickEventAssist)
        .foundBy("qte assist quick time event")
        .needs(needs<quickEventNeeds>)
        .about("Presses the buttons and moves the sticks when a scene asks for it"),
};
static_assert(count(groups) == 4, "each group has its row");

void init() {
    wayToStart.reset();
    control.reset();
    chosen = {};
    conditions = {};
    replayProblem = nullptr;
    for (int32_t i = 0; i < count(groups); i++) {
        groupPages[i] = {.title = groups[i].name, .items = nothing, .opened = openGroup};
    }
}

constexpr Setting settings[] = {
    {"mission_replay", replay.saved()},
};

void frame() {
    wayToStart.update();
    if (areKnown(needs<replayNeeds>)) {
        replay.update();
        constexpr uint32_t readFrames = 15;
        if (chosen.part.record != 0 && frameNumber() % readFrames == 0) {
            readChosen();
        }
    }
    if (areKnown(needs<missionControlNeeds>)) {
        control.update();
    }
}

void render() {
    if (areKnown(needs<missionControlNeeds>)) {
        control.send();
    }
}

} // namespace

const Feature missionsFeature = {.settings = settings, .init = init, .frame = frame, .render = render};

const Page missionsPage = {.title = "Missions", .items = items};
