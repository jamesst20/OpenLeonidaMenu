#pragma once

#include "common/fixed_list.hpp"

enum class MissionKind : uint8_t { Story, Contacts, Races, Activities };

enum class MissionState : uint8_t {
    Unknown, /* the game keeps nothing about it */
    Locked,
    Paused,    /* was open before, but the game does not offer it now */
    Available, /* can be started, though some wait for a time of day or one of the characters */
    Running,
    Done,
};

/* The game's own name for one of its scripts. */
struct ScriptId {
    uint64_t lo = 0;
    uint64_t hi = 0;
};

/* A mission has one part or several, such as one for each way to go on with the story. */
struct MissionPart {
    uint32_t record = 0; /* its number in the game's list of what is open and done; also the key of its title */
    uint64_t script = 0; /* its number in the list of scripts, or 0 */
    uint32_t flags = 0;
    bool isKnown = false;
    bool isOffered = false;
    bool isWaiting = false; /* offered, and everything it needs is there */
    bool isRunning = false;

    [[nodiscard]] bool isOpen() const;
    [[nodiscard]] bool isDone() const;
    [[nodiscard]] bool isHeldBack() const;
    [[nodiscard]] MissionState state() const;
};

struct Mission {
    const char *title = "";
    int32_t number = 0; /* in the story, or 0 */
    MissionPart part;   /* the one that says the most */
};

/* What the game knows about its missions. It is only read. */
class MissionList {
  public:
    static constexpr int32_t most = 160;

    void read(MissionKind kind);

    [[nodiscard]] ol::List<const Mission> missions() const { return missions_; }

  private:
    static constexpr int32_t mostParts = 224;
    static constexpr int32_t textRoom = 8000;

    struct Entry {
        MissionPart part;
        uint32_t summary = 0; /* the parts of a mission share it */
        int32_t number = 0;
    };

    void readCatalogue();
    void readRecords(MissionKind kind);
    void readScripts();
    void addMissions(bool byTitle);
    const char *copyTitle(uint32_t key);

    FixedList<Entry, mostParts> entries_;
    FixedList<Mission, most> missions_;
    FixedList<uint32_t, most> summaries_; /* of each mission */
    char texts_[textRoom] = {};
    int32_t textSize_ = 0;
};

/* The part with this record as it is now. Finding it takes longer than reading it again. */
MissionPart findPart(uint32_t record);

/* The part as it is now. */
MissionPart readAgain(const MissionPart &part);

/* Where it starts. False when the game has no place for it. */
bool findStart(const MissionPart &part, ol::Vec3 &out);

/* The name that natives know its script by, or an empty one. */
ScriptId scriptOf(const MissionPart &part);

/* What the game checks before it starts the mission: pointers to its own conditions, of many kinds. */
using ConditionList = FixedList<uintptr_t, 24>;
ConditionList findConditions(const MissionPart &part);

/* Whether the player is in the middle of a mission. */
bool isAnyMissionRunning();

inline constexpr auto missionNeeds =
    ol::listOf<menu::addresses::missionRecords, menu::addresses::missionScripts, menu::addresses::missionScriptsOn,
               menu::addresses::missionScriptsReady, menu::addresses::missionCatalogue, ol::addresses::inventoryLock,
               ol::addresses::lockEnter, ol::addresses::lockLeave>;
