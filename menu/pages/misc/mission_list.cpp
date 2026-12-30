#include "misc/mission_list.hpp"

#include "common/game_lock.hpp"
#include "common/game_table.hpp"
#include "common/natural_order.hpp"

using namespace ol;

namespace {

/* While it is there, scripts and the game cannot change the lists. */
class ScriptLock : GameLock {
  public:
    ScriptLock() : GameLock(addresses::inventoryLock.get()) {}
};

/* What is open and done, for missions and much else. */
struct RecordSlot {
    uint32_t key;
    uint32_t unknown1[3];
    uintptr_t parent; /* starts with the kind of what is in it */
    uint32_t flags;
    uint32_t unknown2[0x2d];
};

static_assert(sizeof(RecordSlot) == 0xd0, "a record must match the game");
static_assert(offsetof(RecordSlot, flags) == 0x18, "a record must match the game");

struct ScriptSlot {
    uint64_t key;
    uintptr_t script;
};

struct Script {
    ScriptId id;
    uint32_t record = 0;
    uint32_t unknown[7];
    float start[3];
};

static_assert(offsetof(Script, start) == 0x30, "a script must match the game");

struct OnSlot {
    uint64_t key;
};

struct ReadySlot {
    uint64_t key;
    uintptr_t state; /* starts with 0 while it waits for the player */
};

struct CatalogueEntry {
    uint64_t unknown;
    uint32_t number;
    uint32_t record;
    uint32_t summary;
};

using Records = GameTable<RecordSlot>;
using Scripts = GameTable<ScriptSlot>;
using ScriptsOn = GameTable<OnSlot>;
using ScriptsReady = GameTable<ReadySlot>;

constexpr uint32_t flagOpen = 1U << 0U;
constexpr uint32_t flagHeldBack = 1U << 2U;
constexpr uint32_t flagDone = 1U << 7U;
constexpr uint32_t flagSeen = 1U << 8U;

constexpr uint32_t storyKind = 0xbd255b9f;
constexpr uint32_t storyKinds[] = {storyKind, 0x87911b8d, 0x41d4777d, 0x9579356b};
constexpr uint32_t contactKinds[] = {storyKind};
constexpr uint32_t raceKinds[] = {0x4455e100, 0x5d06b770, 0xa46e25bb, 0x08912637};
constexpr uint32_t activityKinds[] = {0x86e92294, 0x9c831454, 0x13b484f0, 0xdb2caedc};

bool contains(List<const uint32_t> list, uint32_t number) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const uint32_t other : list) {
        if (other == number) {
            return true;
        }
    }
    return false;
}

uint32_t kindOf(const RecordSlot &record) {
    return memory::read<uint32_t>(record.parent);
}

template <typename Visit> void forEachInCatalogue(Visit visit) {
    constexpr uintptr_t listField = 0x20;
    constexpr uintptr_t countField = 0x28;
    const uintptr_t catalogue = memory::readPointer(menu::addresses::missionCatalogue.get());
    const uintptr_t list = memory::readPointer(catalogue + listField);
    if (catalogue == 0 || list == 0) {
        return;
    }
    const auto count = memory::read<uint16_t>(catalogue + countField);
    for (uint32_t i = 0; i < count; i++) {
        visit(memory::read<CatalogueEntry>(memory::readPointer(list + (i * sizeof(uintptr_t)))));
    }
}

/* Needs the lock. */
void update(MissionPart &part) {
    const RecordSlot record = Records(menu::addresses::missionRecords).find(part.record);
    part.isKnown = record.key != 0;
    part.flags = record.flags;
    const uint64_t key = part.script;
    part.isOffered = key != 0 && ScriptsOn(menu::addresses::missionScriptsOn).find(key).key == key;
    const uintptr_t state = key != 0 ? ScriptsReady(menu::addresses::missionScriptsReady).find(key).state : 0;
    part.isRunning = memory::read<int32_t>(state) > 0;
    part.isWaiting = state != 0 && !part.isRunning;
}

/* Which part says the most about a mission. One that is done says more than another way that was not taken. */
int32_t weightOf(MissionState state) {
    switch (state) {
    case MissionState::Running:
        return 5;
    case MissionState::Available:
        return 4;
    case MissionState::Done:
        return 3;
    case MissionState::Paused:
        return 2;
    case MissionState::Locked:
        return 1;
    case MissionState::Unknown:
        break;
    }
    return 0;
}

} // namespace

bool MissionPart::isOpen() const {
    return (flags & flagOpen) != 0;
}

bool MissionPart::isDone() const {
    return (flags & flagDone) != 0;
}

bool MissionPart::isHeldBack() const {
    return (flags & flagHeldBack) != 0;
}

MissionState MissionPart::state() const {
    if (!isKnown) {
        return MissionState::Unknown;
    }
    if (isRunning) {
        return MissionState::Running;
    }
    if (isDone()) {
        return MissionState::Done;
    }
    if (isOffered) {
        return MissionState::Available;
    }
    return (flags & (flagOpen | flagSeen)) != 0 ? MissionState::Paused : MissionState::Locked;
}

void MissionList::read(MissionKind kind) {
    entries_.clear();
    missions_.clear();
    summaries_.clear();
    textSize_ = 0;
    {
        const ScriptLock lock;
        if (kind == MissionKind::Story) {
            readCatalogue();
        } else {
            readRecords(kind);
        }
        readScripts();
        for (Entry &entry : entries_) {
            update(entry.part);
        }
    }
    addMissions(kind != MissionKind::Story);
}

void MissionList::readCatalogue() {
    forEachInCatalogue([this](const CatalogueEntry &mission) {
        if (mission.record != 0) {
            entries_.add({
                .part = {.record = mission.record},
                .summary = mission.summary,
                .number = static_cast<int32_t>(mission.number),
            });
        }
    });
}

void MissionList::readRecords(MissionKind kind) {
    FixedList<uint32_t, mostParts> story;
    forEachInCatalogue([&story](const CatalogueEntry &mission) { story.add(mission.record); });
    List<const uint32_t> kinds = contactKinds;
    if (kind == MissionKind::Races) {
        kinds = raceKinds;
    } else if (kind == MissionKind::Activities) {
        kinds = activityKinds;
    }
    Records(menu::addresses::missionRecords).forEach([&](const RecordSlot &record) {
        if (contains(kinds, kindOf(record)) && !story.has(record.key)) {
            entries_.add({.part = {.record = record.key}});
        }
    });
}

/* Only a script knows which record it belongs to. */
void MissionList::readScripts() {
    Scripts(menu::addresses::missionScripts).forEach([this](const ScriptSlot &slot) {
        const uint32_t record = memory::read<Script>(slot.script).record;
        if (record == 0) {
            return;
        }
        for (Entry &entry : entries_) {
            if (entry.part.record == record) {
                entry.part.script = slot.key;
            }
        }
    });
}

/* A copy, because the game can unload its own at any time. nullptr without one. */
const char *MissionList::copyTitle(uint32_t key) {
    const char *const text = gameText(key);
    if (!text || text[0] == '\0') {
        return nullptr;
    }
    const auto size = static_cast<int32_t>(textLength(text)) + 1;
    if (size > textRoom - textSize_) {
        return nullptr;
    }
    char *const copy = &texts_[textSize_];
    __builtin_memcpy(copy, text, static_cast<size_t>(size));
    textSize_ += size;
    return copy;
}

/* The parts of a story mission share a summary, and in the other lists they share a title. */
void MissionList::addMissions(bool byTitle) {
    for (const Entry &entry : entries_) {
        const char *const title = copyTitle(entry.part.record);
        if (!title) {
            continue;
        }
        int32_t index = 0;
        while (index < missions_.size() &&
               !(byTitle ? sameText(missions_[index].title, title) : summaries_[index] == entry.summary)) {
            index++;
        }
        if (index < missions_.size()) {
            Mission &mission = missions_[index];
            if (weightOf(entry.part.state()) > weightOf(mission.part.state())) {
                mission.part = entry.part;
            }
            continue;
        }
        if (byTitle) {
            index = 0;
            while (index < missions_.size() && !comesBefore(title, missions_[index].title)) {
                index++;
            }
        }
        if (missions_.insert(index, {.title = title, .number = entry.number, .part = entry.part})) {
            summaries_.insert(index, entry.summary);
        }
    }
}

MissionPart findPart(uint32_t record) {
    MissionPart part = {.record = record};
    const ScriptLock lock;
    Scripts(menu::addresses::missionScripts).forEach([&part](const ScriptSlot &slot) {
        if (memory::read<Script>(slot.script).record == part.record) {
            part.script = slot.key;
        }
    });
    update(part);
    return part;
}

MissionPart readAgain(const MissionPart &part) {
    MissionPart now = part;
    const ScriptLock lock;
    update(now);
    return now;
}

bool findStart(const MissionPart &part, Vec3 &out) {
    const ScriptLock lock;
    const auto script = memory::read<Script>(Scripts(menu::addresses::missionScripts).find(part.script).script);
    out = {.x = script.start[0], .y = script.start[1], .z = script.start[2]};
    return out.x != 0.0F || out.y != 0.0F;
}

ScriptId scriptOf(const MissionPart &part) {
    const ScriptLock lock;
    return memory::read<Script>(Scripts(menu::addresses::missionScripts).find(part.script).script).id;
}

ConditionList findConditions(const MissionPart &part) {
    constexpr uintptr_t listField = 0x80;
    constexpr uintptr_t countField = 0x88;
    ConditionList found;
    const ScriptLock lock;
    const uintptr_t script = Scripts(menu::addresses::missionScripts).find(part.script).script;
    const uintptr_t list = script != 0 ? memory::readPointer(script + listField) : 0;
    const uint32_t count = list != 0 ? memory::read<uint16_t>(script + countField) : 0;
    for (uint32_t i = 0; i < count; i++) {
        const uintptr_t condition = memory::readPointer(list + (i * sizeof(uintptr_t)));
        if (condition != 0) {
            found.add(condition);
        }
    }
    return found;
}

bool isAnyMissionRunning() {
    const ScriptLock lock;
    const Scripts scripts(menu::addresses::missionScripts);
    const Records records(menu::addresses::missionRecords);
    bool isRunning = false;
    ScriptsReady(menu::addresses::missionScriptsReady).forEach([&](const ReadySlot &slot) {
        if (memory::read<int32_t>(slot.state) > 0) {
            const uint32_t record = memory::read<Script>(scripts.find(slot.key).script).record;
            isRunning = isRunning || (record != 0 && contains(storyKinds, kindOf(records.find(record))));
        }
    });
    return isRunning;
}
